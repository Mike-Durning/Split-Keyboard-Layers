// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Threading;
using System.Linq;
using System.Globalization;
using System.Collections.Generic;

sealed class Session {
    readonly string folder;
    readonly Action<string,string> status;
    readonly Action<bool> gate;
    readonly HostEvents host;
    public readonly ManualResetEvent Done=new ManualResetEvent(false);
    public Session(string path,HostEvents input,Action<string,string> update,Action<bool> control){
        folder=path;status=update;host=input;gate=control;
    }
    void Log(string text){
        File.AppendAllText(Path.Combine(folder,"progress.txt"),text+Environment.NewLine);
    }
    public string Primary {get;private set;}
    void Defaults(Protocol p){
        Sample[] pair=Capture.Check(p);
        if(Primary==null)Primary=pair[0].Side;
        if(Primary!=pair[0].Side || Primary==pair[1].Side || pair.Any(s=>s.Mode!=64 || s.V[66]!=0 || s.V[67]!=0 || s.V[62]!=1))
            throw new IOException("Expected linked Kyria I with stable USB orientation and default typing.");
    }
    void Restore(Protocol p) {
        Exception last=null;
        for(int i=0;i<4;i++) {
            try{p.Typing();last=null;break;}
            catch(Exception ex){last=ex;Thread.Sleep(350);}
        }
        if(last!=null) throw new IOException("Typing restore unconfirmed. Release keys and reconnect USB.");
        Log("Typing restore acknowledged");
    }
    void Windows(Protocol p,int[] start,int[] end){
        var rows=new List<string>{Sample.Header()};
        for(int side=0;side<2;side++) {
            int n=(end[side]-start[side])&65535;
            if(n<1 || n>54)throw new IOException("Incomplete firmware history range");
            for(int i=1;i<=n;i++){
                var s=p.Get(side,(start[side]+i)&65535,true);
                if((s.Side==Primary)!=(side==0))throw new IOException("USB orientation changed");
                rows.Add(s.Csv("windows",i));
            }
            File.WriteAllLines(Path.Combine(folder,"firmware.csv"),rows);
        }
    }
    static int[] Anchor(Protocol p) {return new[]{p.Latest(0),p.Latest(1)};}
    public void Run(){
        Thread.CurrentThread.CurrentCulture=CultureInfo.InvariantCulture;
        try{
            using(var device=new Device())
            using(var usb=new UsbClock()){
                Protocol p=new Protocol(device,Thread.Sleep);
                Defaults(p);
                Log(Primary+" USB confirmed, both halves in default typing");
                p.RequireGamingPair();
                status("Waiting for Windows","Allow the USB timing helper in the Windows prompt. Keep the keys released.");
                usb.Open();
                Log(usb.Note);
                if(Done.WaitOne(0))return;
                status("Preparing the test","Keep all switches released until the green prompt appears.");
                int[] start,end;
                uint sequence;
                uint[] before,after;
                try{
                    Profile.Parse("--gaming","detail").Apply(p,Thread.Sleep);
                    Log("Gaming Mode with reactivation, flags 21 and 5/5 verified on both halves");
                    sequence=Timeline.Begin(p);
                    usb.Mark(p);
                    start=Anchor(p);
                    before=Timeline.Snapshot(p);
                    Log("Ready");
                    gate(true);
                    Done.WaitOne(46000);
                    gate(false);
                    status("Stop tapping","Finishing the last timing window and restoring typing defaults.");
                    Log("Left and right taps "+host.Edges.Left+" / "+host.Edges.Right);
                    Thread.Sleep(1350);
                    after=Timeline.Snapshot(p);
                    end=Anchor(p);
                } finally {Restore(p);}
                try{usb.Finish();}catch(Exception ex){usb.Note="USB timing unavailable, "+ex.Message;}
                Log(usb.Note);
                host.Save(folder,usb);
                Timeline.SaveHandoffs(folder,before,after);
                status("Reading the results","Typing restored. Checking the recorded intervals.");
                int events;
                try{
                    events=Timeline.Save(p,sequence,folder);
                    Log("Captured "+events+" event durations");
                    Windows(p,start,end);
                } finally {
                    Thread.Sleep(1300);
                    Defaults(p);
                    Log("Verified restored typing on both halves");
                }
                if(!host.Valid(usb,events))throw new IOException("Incomplete timing match. See the session files.");
                Log("Complete");
            }
        }catch(Exception error){
            Log("Error "+error.GetBaseException().Message);
            status("Test stopped",error.GetBaseException().Message);
        }
    }
}
