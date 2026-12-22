// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Globalization;
using System.Threading;

sealed class Profile {
    public const int DefaultMode=64;
    public int Mode;
    public ushort Game;
    public static Profile Controller(ushort id,bool detail) {
        int i=Array.IndexOf(Installed.Ids,id);
        if(i<0)throw new IOException("Unknown controller profile ID.");
        var p=new Profile{Mode=DefaultMode,Game=id};
        Array.Copy(Installed.Defaults[i],p.Options,22);
        if(detail)p.Options[0]|=1;
        return p;
    }
    public readonly byte[] Options=new byte[22];
    static byte Code(string s) {
        s=s.ToUpperInvariant();
        if(s=="LEFT")return 80;
        if(s=="RIGHT")return 79;
        if(s.Length==1 && s[0]>='A' && s[0]<='Z')return (byte)(s[0]-'A'+4);
        int x;
        if(s.StartsWith("#") && int.TryParse(s.Substring(1),out x) && x>=4 && x<=115)return (byte)x;
        throw new IOException("Use a letter, Left, Right or #4 through #115 for a HID usage.");
    }
    static byte Number(string s,int lo,int hi) {
        byte x;
        if(!byte.TryParse(s,NumberStyles.None,CultureInfo.InvariantCulture,out x)||x<lo||x>hi)
            throw new IOException("Numeric option out of range.");
        return x;
    }
    static byte Position(string s) {
        string[] rc=s.Split(',');
        if(rc.Length!=2) throw new IOException("Use row,column as shown by Vial.");
        int r=Number(rc[0],0,7),c=Number(rc[1],0,6);
        if(((0x3f7f7e7e>>((r%4)*8+c))&1)==0)throw new IOException("Unused position.");
        return (byte)(r*7+c+1);
    }
    static byte Edge(string s) {
        if(s.Length<2 || (s[0]!='e' && s[0]!='d')) throw new IOException("Use e5 or d5 for each edge.");
        return (byte)(Number(s.Substring(1),1,20)+(s[0]=='d'?128:0));
    }
    public static Profile Parse(params string[] a) {
        var p=new Profile();
        if(a.Length>0 && a[0]=="--gaming") {a=(string[])a.Clone();a[0]="--melee";}
        if(a.Length==1 && a[0]=="--defaults") return new Profile {Mode=DefaultMode};
        if(a.Length==1 && a[0]=="--recovery") return p;
        if((a.Length==1 || a.Length==2 && a[1]=="detail") && (a[0]=="--melee" || a[0]=="--control")) {
            var game=Controller(Installed.Ids[0],a.Length==2);
            if(a[0]=="--control"){game.Game=0; game.Options[0]&=251;}
            return game;
        }
        if((a.Length==2 || a.Length==3 && a[2]=="detail") && a[0]=="--profile"){
            ushort id;
            if(!ushort.TryParse(a[1],out id))throw new IOException("Use --profile ID [detail]");
            return Controller(id,a.Length==3);
        }
        const string usage="Use --set normal|off|stats 20|10|5|30 eager|defer|e5,e5 230400|460800|921600 [detail] [pair=A,D|gaming|control] [ctrl=row,col] [key=row,col:e5] [nkro]";
        if(a.Length<5 || a[0]!="--set")throw new IOException(usage);
        int t=Array.IndexOf(new[]{"20","30","10","5"},a[2]);
        int b=Array.IndexOf(new[]{"230400","460800","921600"},a[4]);
        int o=Array.IndexOf(new[]{"normal","off","stats"},a[1]);
        if(t<0||b<0||o<0)throw new IOException(usage);
        p.Mode=t+8*o+32*b;
        byte[] v=p.Options;
        if(a[3]=="defer")p.Mode+=4;
        else if(a[3]!="eager") {
            string[] e=a[3].Split(',');
            if(e.Length!=2)throw new IOException(usage);
            v[1]=Edge(e[0]); v[2]=Edge(e[1]);
        }
        int next=6;
        for(int i=5;i<a.Length;i++){
            string arg=a[i];
            if(arg=="detail")v[0]|=1;
            else if(arg=="melee" || arg=="gaming" || arg=="control") {
                if((v[0]&16)!=0)throw new IOException(usage);
                v[0]|=(byte)(arg=="control"?16:20);
            }
            else if(arg=="nkro")v[0]|=8;
            else if(arg.StartsWith("ctrl=")) v[5]=Position(arg.Substring(5));
            else if(arg.StartsWith("key=")){
                string[] parts=arg.Substring(4).Split(':');
                if(parts.Length!=2 || next>=22)throw new IOException("Use up to eight key=row,col:e5 overrides.");
                byte pos=Position(parts[0]);
                for(int j=6;j<next;j+=2)if(v[j]==pos) throw new IOException("Duplicate override.");
                v[next++]=pos; v[next++]=Edge(parts[1]);
            } else if(arg.StartsWith("pair=")){
                string[] keys=arg.Substring(5).Split(',');
                if(keys.Length!=2 || v[3]!=0)throw new IOException(usage);
                v[3]=Code(keys[0]);v[4]=Code(keys[1]);
                if(v[3]==v[4])throw new IOException("Directions must differ.");
                v[0]|=2;
            } else throw new IOException(usage);
        }
        if((v[0]&16)!=0 && ((v[0]&10)!=0 || v[5]!=0))throw new IOException("Gaming Mode cannot use typing assignments or NKRO.");
        return p;
    }
    public static Profile Speed(int baud) {
        return Parse("--set","normal","20","eager",baud.ToString(),"detail");
    }
    public void Apply(Protocol protocol,Action<int> wait) {
        bool pad=(Options[0]&16)!=0;
        if(pad)protocol.RequireGamingPair();
        try {
            uint tag=protocol.Configure(this);
            wait(2600);
            foreach(var s in Capture.Check(protocol))
                if(s.Mode!=Mode || s.V[66]!=tag || s.V[67]!=Options[0] || s.V[68]!=Options[1] ||
                   s.V[69]!=Options[2] || s.V[62]!=1 || s.V[63]!=0)
                    throw new IOException("Both halves must agree and stay linked at the requested rate.");
            if(pad && protocol.Selected()!=(Game==0?Installed.Ids[0]:Game))
                throw new IOException("Unexpected active game.");
        } catch(Exception e) {
            if(!pad)throw;
            try {protocol.Typing();}
            catch(Exception restore) {
                throw new IOException(e.Message+" Keyboard restore unconfirmed. "+restore.Message);
            }
            throw new IOException(e.Message+" The primary confirmed Keyboard mode.");
        }
    }
}
