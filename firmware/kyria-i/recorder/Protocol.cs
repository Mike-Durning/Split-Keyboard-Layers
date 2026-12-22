// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Threading;

interface IPort { byte[] Exchange(byte[] request); }

sealed class Protocol {
    readonly IPort port;
    readonly Action<int> sleep;
    byte token;
    public Protocol(IPort device, Action<int> wait) { port=device; sleep=wait; }

    byte[] Read(int op, int id, int page, byte[] settings=null,ushort game=0) {
        var req = new byte[33];
        req[1]=0xda; req[2]=75; req[3]=6; req[4]=(byte)op;
        req[5]=(byte)id; req[6]=(byte)(id>>8); req[7]=(byte)page; req[8]=++token;
        if(settings!=null) {
            Array.Copy(settings,0,req,9,22);
            req[31]=(byte)game;req[32]=(byte)(game>>8);
        }
        for(int attempt=0; attempt<35; attempt++) {
            byte[] b=port.Exchange(req);
            if(b.Length!=33 || b[0]!=0 || b[1]!=0xda || b[2]!=75 || b[3]!=6 ||
               b[7]!=page || b[8]!=token)
                throw new IOException("Unexpected reply. Close Vial and check that both halves run Kyria I.");
            int route=op==5?(page==2?1:0):op;
            if(b[4]==0x40 && ((route&1)!=0 || op==4)) { sleep(3); continue; }
            if(b[4]==0 && op==4) throw new IOException("Settings refused. Release all keys and check the profile.");
            if(b[4]==0)
                throw new IOException("Window unavailable. Check both halves, allow five seconds after power-up and retry.");
            if((b[4]&254)!=(128+((route&1)==0?2:0)) || ((route&2)==0 && BitConverter.ToUInt16(b,5)!=id))
                throw new IOException("Stale window or invalid role.");
            return b;
        }
        throw new IOException("The remote half is not responding. Check its firmware and link.");
    }
    public byte[] TimingPage(int page,int id) {
        byte[] reply=Read(5,id&65535,page);
        byte[] body=new byte[24];
        Array.Copy(reply,9,body,0,24);
        return body;
    }
    // Allow emergency return to typing even during peer loss. Require a
    // versioned response from the primary and its zero-profile acknowledgement.
    public void Typing() {
        Latest(0);
        if(BitConverter.ToUInt32(Read(4,0x4b43,Profile.DefaultMode,new byte[22]),9)!=0)
            throw new IOException("Typing mode was not confirmed.");
    }
    public void RequireGamingPair() {
        foreach(int page in new[]{0,2}) {
            byte[] info=TimingPage(page,0);
            if(BitConverter.ToUInt32(info,0)!=Installed.Signature || BitConverter.ToUInt32(info,16)!=256 ||
                BitConverter.ToUInt32(info,20)!=1)
                throw new IOException("Install the matching Kyria I firmware on both halves.");
        }
    }
    public ushort Selected(){
        byte[] status=TimingPage(4,0);
        if(BitConverter.ToUInt32(status,0)!=Installed.Signature)
            throw new IOException("Use the matching Kyria I tools.");
        return BitConverter.ToUInt16(status,4);
    }
    public uint Configure(Profile mode) {
        // Require matching replies from both controllers before changing a setting.
        Get(0,Latest(0),false);
        Get(1,Latest(1),false);
        return BitConverter.ToUInt32(Read(4,0x4b43,mode.Mode,mode.Options,mode.Game),9);
    }
    public int Latest(int remote) { return BitConverter.ToUInt16(Read(2+remote,0,0),5); }
    public Sample Get(int remote,int id,bool full=true) {
        var row = new Sample();
        int pages=Fields.Names.Length/6;
        for(int p=0;p<pages+(full?3*Fields.Traces.Length:0);p++) {
            if(p>=pages && (row.V[71]&(1u<<((p-pages)/3)))==0)continue;
            byte[] b=Read(remote,id,p);
            string side=(b[4]&1)==1?"Left":"Right";
            if(p>0 && side!=row.Side) throw new IOException("Side changed during download.");
            row.Side=side;
            row.Role=remote==0?"USB":"Remote";
            row.Id=id;
            for(int j=0;j<6;j++) row.V[p*6+j]=BitConverter.ToUInt32(b,9+j*4);
        }
        row.Validate(full);
        return row;
    }
}

sealed class Sample {
    public string Side,Role;
    public int Id;
    public uint[] V=new uint[Fields.Names.Length+18*Fields.Traces.Length];
    public double Hz { get { return V[0]*1e6/V[1]; } }
    public uint Mode { get { return V[54]; } }
    public void Validate(bool full) {
        if(V[0]==0 || V[1]<1000000 || V[18]==0 || V[19]==0 || V[9]>V[0] ||
           V[2]>V[3] || V[3]>V[4] || V[4]>V[5] || V[5]>256 || V[5]>V[6] ||
           Mode>=96 || (Mode&24)==24 || V[55]!=(230400u<<(int)(Mode>>5)) || V[62]>1)
            throw new IOException("Invalid interval statistics or settings.");
        if(V[67]>31 || ((V[67]&20)==4) || ((V[67]&16)!=0 && (V[67]&10)!=0) || (V[71]>>Fields.Traces.Length)!=0)throw new IOException("Invalid trace flags.");
        if(full) for(int i=0;i<Fields.Traces.Length;i++) {
            int index=Fields.Names.Length+i*18;
            uint n=0;
            for(int j=3;j<18;j++)n+=(V[index+j]&65535)+(V[index+j]>>16);
            if(V[index]!=n || ((V[71]>>i)&1)!=(n>0?1u:0u))throw new IOException("Corrupt histogram.");
        }
    }
    public static string Header() {
        string header="Capture,Sample,Side,Role,WindowID,Hz,ScanMean_us,Core0Mean_us,Settle_us,Debounce,OLED,"+
            "ConsumeMean_us,ReportMean_us,RxAgeMean_us,RxReportMean_us,RttMean_us,"+
            String.Join(",",Fields.Names);
        var names=new System.Collections.Generic.List<string>();
        foreach(string t in Fields.Traces){
            names.Add(t+"N");names.Add(t+"Sum_us");names.Add(t+"Max_us");
            for(int j=0;j<15;j++)names.Add(t+"Bins"+j);
        }
        return header+","+String.Join(",",names);
    }
    static string Edge(uint e){return ((e&128)==0?"e":"d")+(e&127);}
    string Avg(int n) { return V[n]==0?"":((double)V[n+1]/V[n]).ToString("F2"); }
    public string Csv(string label,int index) {
        string[] displays={"normal","off","stats"};
        int[] delays={20,30,10,5};
        return String.Join(",",label,index,Side,Role,Id,Hz.ToString("F2"),
            ((double)V[1]/V[0]).ToString("F2"),((double)V[19]/V[18]).ToString("F2"),
            delays[Mode&3],V[68]!=0?Edge(V[68])+"-"+Edge(V[69]):(Mode&4)!=0?"defer":"eager",displays[(Mode>>3)&3],
            Avg(15),Avg(21),Avg(24),Avg(27),Avg(31)) + "," + String.Join(",",V);
    }
    public void Print() {
        Console.WriteLine("{0,-5} {1,-6}  {2,8:F1} Hz    p99 {3,4}   max {4,6} us   missed {5,4}   loss {6,3}",
            Side,Role,Hz,V[4]==256?">255":V[4].ToString(),V[6],V[8],V[13]+V[41]);
    }
}
