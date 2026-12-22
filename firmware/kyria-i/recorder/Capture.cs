// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Collections.Generic;
using System.Text.RegularExpressions;

static class Capture {
    public static bool Rejected;
    public static string Save(string folder,string label,List<string> csv,string reason="") {
        string name=Path.Combine(folder,"Kyria-I-"+label+"-"+DateTime.Now.ToString("yyyyMMdd-HHmmss-fff")+".csv");
        using(var stream=new FileStream(name,FileMode.CreateNew,FileAccess.Write))
        using(var file=new StreamWriter(stream))foreach(string line in csv)file.WriteLine(line);
        if(Rejected)File.WriteAllText(name+".rejected",reason.Length>0?reason:"Configuration or reliability exception. Exclude from recommendations.");
        Console.WriteLine("Saved "+name);
        return name;
    }
    public static Sample[] Check(Protocol p) {
        Sample a=p.Get(0,p.Latest(0),false), b=p.Get(1,p.Latest(1),false);
        if(a.Side==b.Side) throw new IOException("Both halves report the same side.");
        if(a.Mode!=b.Mode || a.V[66]!=b.V[66] || a.V[67]!=b.V[67]) throw new IOException("Settings differ. Wait three seconds and retry.");
        Console.WriteLine("{0} USB, {1} remote. {2} baud, profile {3}.",a.Side,b.Side,a.V[55],a.Mode);
        Console.WriteLine("Detailed {0}, direct {1}, REACTIVATE {2}, NKRO {3}, overrides {4}, gamepad {5}.",
            (a.V[67]&1)!=0,(a.V[67]&2)!=0,(a.V[67]&4)!=0,(a.V[67]&8)!=0,a.V[70],(a.V[67]&16)!=0);
        Console.WriteLine("Options tag {0}. Linked {1}.",a.V[66],a.V[62]==1 && b.V[62]==1);
        if(a.V[56]>0 || b.V[56]>0)
            Console.WriteLine("Saved lighting assignments at startup (inactive): USB {0}, remote {1}.",a.V[56],b.V[56]);
        return new Sample[]{a,b};
    }
    public static List<string> Run(Protocol p,string label,Action<int> sleep,int expected=-1,int windows=30,int flags=1) {
        if(!Regex.IsMatch(label,@"^[A-Za-z][A-Za-z0-9_-]{0,39}$"))
            throw new IOException("Use a short label such as idle-1 or rapid-2.");
        if(windows!=8 && windows!=30)throw new IOException("Choose 8 or 30 windows.");
        var first=Check(p);
        if(first[0].V[62]!=1 || first[1].V[62]!=1 ||
            (expected>=0 && (first[0].Mode!=expected || first[0].V[67]!=flags)))
            throw new IOException("Unlinked or unexpected profile before countdown.");
        Console.WriteLine("Start now. The recorder will make no timing requests during the countdown.");
        for(int i=windows+3;i>0;i--) {
            Console.Write("\rSeconds left  {0,2}    ",i);
            sleep(1000);
        }
        Console.WriteLine("\nDone. Reading complete windows per half...");
        int[] anchor={p.Latest(0),p.Latest(1)};
        for(int r=0;r<2;r++) {
            int elapsed=(anchor[r]-first[r].Id)&65535;
            if(elapsed<windows+1 || elapsed>=64) throw new IOException("Incomplete history or a restart. Repeat this run.");
        }
        var csv=new List<string>{Sample.Header()};
        bool bad=false;
        for(int i=0;i<windows;i++) {
            for(int r=0;r<2;r++) {
                Sample s=p.Get(r,(anchor[r]-windows+i)&65535);
                if(s.Side!=first[r].Side) throw new IOException("Side changed during capture.");
                uint[] v=s.V;
                if(s.Mode!=first[r].Mode || v[66]!=first[r].V[66] || v[8]+v[34]+v[37]+v[40]+v[48]+v[61]+v[79]+v[80]+ v[13]+v[14]+v[35]+v[36]+v[38]+v[41]+v[46]+v[47]+
                   v[57]+v[58]+v[60]+v[63]!=0 || v[62]!=1) bad=true;
                s.Print();
                csv.Add(s.Csv(label,i+1));
            }
        }
        try {
            var last=Check(p);
            if(last[0].Mode!=first[0].Mode || last[0].V[66]!=first[0].V[66] || last[0].V[62]!=1 || last[1].V[62]!=1) bad=true;
        } catch(IOException) {bad=true;}
        if(bad) Console.WriteLine("Warning: loss, link or display faults, or configuration changes. Inspect CSV before using results.");
        Rejected=bad;
        return csv;
    }
}
