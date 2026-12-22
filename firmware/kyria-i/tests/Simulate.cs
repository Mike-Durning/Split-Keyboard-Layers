// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Collections.Generic;
using System.Globalization;
using System.Threading;

sealed class Mock : IPort {
    public int Countdown, Invalid, Calls, Seconds=33;
    public byte Flags;
    public int Applied,Restores;
    public bool WrongGame,WrongPeer;
    ushort selected;
    readonly byte[] fixture;
    bool pending;
    public Mock(int left) { fixture=File.ReadAllBytes("fixture"+left+".bin"); }
    public byte[] Exchange(byte[] q) {
        if(Countdown>0 && Countdown<Seconds) throw new Exception("Queries during countdown");
        Calls++;
        if(q[3]!=6)throw new Exception("Firmware protocol version");
        if(q[4]==5) {
            var info=(byte[])q.Clone();
            info[4]=(byte)(q[7]==2?129:131);
            if(q[7]!=2 || !WrongPeer)Array.Copy(BitConverter.GetBytes(Installed.Signature),0,info,9,4);
            info[26]=1;info[29]=1;
            if(q[7]==4)Array.Copy(BitConverter.GetBytes(WrongGame?(ushort)42:selected),0,info,13,2);
            return info;
        }
        if(q[4]==4 && (q[9]&16)!=0) {
            if(BitConverter.ToUInt16(q,31)!=1 || q[9]!=20 || q[10]!=5 || q[11]!=5)
                throw new Exception("Installed options mismatch");
            var reply=(byte[])q.Clone();
            if(++Applied<3){reply[4]=64;return reply;}
            reply[4]=131;Flags=20;selected=1;
            Array.Clear(reply,9,24);
            return reply;
        }
        if(q[4]==4) {
            Restores++;selected=0;Flags=0;
            if(q[5]!=67 || q[6]!=75 || q[7]!=64)
                throw new Exception("Unexpected control request");
            for(int i=9;i<31;i++)if(q[i]!=0)throw new Exception("Unexpected typing configuration");
            var ack=(byte[])q.Clone();ack[4]=131;return ack;
        }
        int page=q[7], remote=q[4]&1;
        var b=new byte[33];
        Array.Copy(fixture,33*page,b,0,33);
        if(remote!=0) b[4]^=3;
        if(remote!=0 && !pending) { b[4]=64; pending=true; }
        else pending=false;
        int seq=(q[4]&2)!=0?((65515+Countdown+remote)&65535):BitConverter.ToUInt16(q,5);
        b[5]=(byte)seq; b[6]=(byte)(seq>>8); b[8]=q[8];
        if(page==11 && Flags!=0){
            b[13]=Flags;
            if(selected!=0){Array.Clear(b,9,4);b[17]=5;b[21]=5;}
        }
        if(selected!=0 && page==10){b[17]=1;Array.Clear(b,21,4);}
        if(page==9 && Flags!=0){b[9]=64;Array.Copy(BitConverter.GetBytes(921600),0,b,13,4);}
        if(Invalid==1) b[3]=2;
        if(Invalid==2) b[4]^=2;
        if(Invalid==3) b[5]++;
        if(Invalid==4) b[7]++;
        if(Invalid==5) b[8]++;
        if(Invalid==6) return new byte[16];
        if(Invalid==7) Array.Clear(b,9,4);
        if(Invalid==8) b[0]=1;
        if(Invalid==9) b[4]=64;
        if(Invalid==10) b[4]=0;
        if(Invalid==11 && page==11)b[32]=255;
        if(Invalid==12 && page==14+19*3) b[9]++;
        if(page==10)Array.Copy(BitConverter.GetBytes(unchecked((uint)((seq+100)&65535)*1000000)),0,b,29,4);
        return b;
    }
    public void Delay(int ms) { if(ms==1000)Countdown++; }
}
class Simulate {
    static void CheckTrial(List<string> csv) {
        string[][] rows=csv.GetRange(1,60).ConvertAll(line=>line.Split(',')).ToArray();
        int activity=16+Array.IndexOf(Fields.Names,"Consumed");
        int peer=16+Array.IndexOf(Fields.Names,"RemoteRx");
        foreach(var row in rows) {
            row[16+Array.IndexOf(Fields.Names,"Baud")]="921600";
            row[16+Array.IndexOf(Fields.Names,"OptionsFlags")]="1";
            row[activity]=row[peer]="0";
        }
        var usb=rows[0];
        usb[16+Array.IndexOf(Fields.Names,"RttN")]="1";
        if(TrialChecks.Reason(rows,921600,true,false,false)!="")throw new Exception("Idle");
        usb[peer]="1";
        if(!TrialChecks.Reason(rows,921600,false,false,false).StartsWith("Missing"))throw new Exception("Missing USB activity");
        usb[activity]="1";
        if(TrialChecks.Reason(rows,921600,false,false,false)!="" ||
           !TrialChecks.Reason(rows,921600,true,false,false).StartsWith("Activity") ||
           !TrialChecks.Reason(rows,921600,false,true,false).Contains("focus") ||
           !TrialChecks.Reason(rows,921600,false,false,true).Contains("counter") ||
           !TrialChecks.Reason(rows,460800,false,false,false).Contains("baud"))
            throw new Exception("Trial acceptance or reason");
        usb[peer]="0";
        if(!TrialChecks.Reason(rows,921600,false,false,false).StartsWith("Missing"))throw new Exception("Missing peer");
    }
    public static void Main() {
        Thread.CurrentThread.CurrentCulture=CultureInfo.InvariantCulture;
        TextWriter output=Console.Out;
        Console.SetOut(TextWriter.Null);
        var standard=Profile.Parse("--defaults");
        if(standard.Mode!=64 || Array.Exists(standard.Options,x=>x!=0) ||
            standard.Mode!=Profile.Parse("--set","normal","20","eager","921600").Mode ||
            Profile.Parse("--recovery").Mode!=0)throw new Exception("Startup profile mismatch");
        output.WriteLine("Normal defaults 921600 / recovery 230400 and zero profile extensions passed");
        Profile cfg=Profile.Parse("--set","normal","20","e3,e2","460800","pair=A,D","ctrl=1,6","detail","key=0,1:d5","nkro");
        if(cfg.Mode!=32 || cfg.Options[0]!=11 || cfg.Options[5]!=14 || cfg.Options[7]!=133)throw new Exception("Profile encoding");
        foreach(var mode in new[]{"--melee","--control"}) {
            foreach(bool detail in new[]{false,true}) {
                var pad=detail?Profile.Parse(mode,"detail"):Profile.Parse(mode);
                byte flags=(byte)((mode=="--melee"?20:16)+(detail?1:0));
                if(pad.Mode!=64 || pad.Options[0]!=flags || pad.Options[1]!=5 || pad.Options[2]!=5)
                    throw new Exception("Melee flags");
                for(int i=3;i<22;i++)if(pad.Options[i]!=0)throw new Exception("Inherited binding");
            }
        }
        foreach(var opt in new[]{"pair=A,D","ssbm=A,D","nkro","ctrl=1,6","control"}) {
            try { Profile.Parse("--set","normal","20","e5,e5","921600","melee",opt);throw new Exception("Accepted "+opt); }
            catch(IOException) { }
        }
        foreach(int failure in new[]{0,1,2}) {
            var testPort=new Mock(1){WrongPeer=failure==1,WrongGame=failure==2};
            var p=new Protocol(testPort,testPort.Delay);
            try {
                Profile.Parse("--profile","1").Apply(p,testPort.Delay);
                if(failure!=0 || testPort.Applied!=3 || p.Selected()!=1)throw new Exception("Selection");
            } catch(IOException) {
                if(failure==0 || (failure==1 && (testPort.Applied!=0 || testPort.Restores!=0)) ||
                   (failure==2 && (testPort.Applied!=3 || testPort.Restores!=1)))throw;
            }
        }
        try { Profile.Parse("--profile","42");throw new Exception("Test game installed"); } catch(IOException) {}
        output.WriteLine("Profile ID, pending acknowledgement, mismatched peer and typing rollback passed");
        var shortPort=new Mock(1){Seconds=11,Flags=21};
        var test=new Protocol(shortPort,shortPort.Delay);
        if(Capture.Run(test,"ssbm-short-test",shortPort.Delay,64,8,21).Count!=17)throw new Exception("Short session");
        shortPort.Countdown=0; test.Typing();
        output.WriteLine("Gamepad flags, excluded typing options, short recording and USB-only typing command passed");
        for(int left=0;left<2;left++) {
            var port=new Mock(left);
            var p=new Protocol(port,port.Delay);
            List<string> csv=Capture.Run(p,"sim",port.Delay);
            File.WriteAllLines("simulated-"+left+".csv",csv);
            if(csv.Count!=61 || port.Countdown!=33) throw new Exception("Capture shape");
            for(int i=0;i<60;i++) {
                var s=csv[i+1].Split(',');
                int r=i%2;
                if(s.Length!=640 || s[2]!=((left^r)==1?"Left":"Right") || s[3]!=(r==0?"USB":"Remote") ||
                   int.Parse(s[4])!=((65515+33+r-30+i/2)&65535) || s[5]!="8000.00" || s[6]!="125.00")
                    throw new Exception("Bad record");
            }
            if(left==1) {
                CheckTrial(csv);
                output.WriteLine("Trial acceptance, per-hand activity, focus, profile and rejection reason checks passed");
            }
            for(int i=1;i<=12;i++) {
                port.Invalid=i;
                try { p.Get(i==9?1:0,1); throw new Exception("Accepted malformed reply "+i); }
                catch(IOException) { }
            }
            output.WriteLine("USB "+(left==0?"right":"left")+": 60 buffered rows, 640 fields, ID rollover, remote pending, countdown, 12 malformed response cases passed");
        }
    }
}
