// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Globalization;

sealed class SplitForm : Form {
    static readonly int[] baud={230400,460800,921600,921600,460800,230400};
    static readonly string[] phases={"idle","rapid","chords"};
    static readonly string[] cues={
        "Hands off the keyboard.",
        "Alternate ordinary letters rapidly on both halves.",
        "Hold left Shift while tapping right letters, then swap hands.\nAvoid shortcuts and use only Shift and letters."};
    readonly Button start=new Button();
    readonly Label title,detail,foot,caption;
    readonly Color ink=Color.FromArgb(22,36,57), accent=Color.FromArgb(0,106,91);
    int step;
    bool running, measuring;
    volatile bool focusLost;
    Label Line(int top,int height,int size,Color color,bool bold) {
        var l=new Label {Bounds=new Rectangle(18,top,664,height),ForeColor=color,
            Font=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular),
            TextAlign=ContentAlignment.MiddleCenter};
        Controls.Add(l);
        return l;
    }
    SplitForm() {
        Text="Kyria I  |  Left USB split benchmark";
        StartPosition=FormStartPosition.CenterScreen;
        FormBorderStyle=FormBorderStyle.FixedDialog;
        MaximizeBox=false;
        BackColor=Color.White;
        AutoScaleDimensions=new SizeF(96,96);
        AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(700,418);
        caption=Line(15,34,11,accent,true);
        title=Line(55,66,24,ink,true);
        detail=Line(125,97,12,ink,false);
        foot=Line(299,104,10,Color.DimGray,false);
        start.Bounds=new Rectangle(169,232,362,54);
        start.BackColor=accent;start.ForeColor=Color.White;
        start.FlatStyle=FlatStyle.Flat;start.Font=new Font("Segoe UI",12,FontStyle.Bold);
        start.TabStop=false;start.Click+=delegate{BeginRun();};
        Controls.Add(start);
        FormClosing+=delegate(object sender,FormClosingEventArgs ev){
            if(running && ev.CloseReason==CloseReason.UserClosing)ev.Cancel=true;
        };
        Deactivate+=delegate{if(measuring)focusLost=true;};
        title.Text="Ready for the split test";
        detail.Text="Close Vial. Keep USB on the left. Start on Kyria I defaults.\nEach click records one 33-second run and restores defaults.\nThe session uses temporary settings and saves counters only.";
        foot.Text="Normal OLEDs   /   20 microseconds   /   C debounce   /   Detailed timing\nEach workload runs forward and in reverse. Pause or close between runs.";
        Next();
    }
    void Next() {
        if(step>=18) {
            caption.Text="KYRIA I   /   COMPLETE";
            start.Text="Finish";
        } else {
            caption.Text=String.Format("KYRIA I    /    LEFT USB    /    {0} OF 18",step+1);
            start.Text="Start "+phases[step/6]+" at "+baud[step%6]+" baud";
        }
        start.Visible=true;
    }
    void BeginRun() {
        if(running)return;
        if(step>=18){Close();return;}
        running=true;focusLost=false;
        start.Visible=false;title.Text="Checking both halves";
        detail.Text="Release all keys. Keep this window focused.";
        foot.Text="Wait for the countdown.";
        new Thread(Measure){IsBackground=true}.Start();
    }
    void ShowStatus(string a,string b,string c) {
        Invoke((Action)delegate{title.Text=a;detail.Text=b;foot.Text=c;});
    }
    void Measure() {
        Thread.CurrentThread.CurrentCulture=CultureInfo.InvariantCulture;
        int i=step,rate=baud[i%6],phase=i/6,seconds=33;
        string label=phases[phase]+"-"+rate+"-"+(1+i%6/3);
        string message="",summary="",saved=null;
        bool restore=false,ok=false;
        try {
            using(var d=new Device()) {
                var p=new Protocol(d,Thread.Sleep);
                var first=global::Capture.Check(p);
                if(first[0].Side!="Left" || first.Any(s=>s.Mode!=Profile.DefaultMode||s.V[66]!=0||s.V[62]!=1))
                    throw new IOException("Use left USB with both halves linked at Kyria I defaults.");
                try {
                    restore=true;
                    Profile.Speed(rate).Apply(p,Thread.Sleep);
                    var rows=global::Capture.Run(p,label,delegate(int ms) {
                        if(seconds==33) Invoke((Action)delegate {
                            measuring=true;
                            if(!ContainsFocus && ActiveForm!=this) focusLost=true;
                        });
                        ShowStatus(seconds+" seconds left",cues[phase],rate+" baud   /   "+phases[phase]+"   /   keep focus here");
                        Thread.Sleep(ms);
                        if(--seconds==0) {
                            Invoke((Action)delegate{measuring=false;});
                            ShowStatus("Stop typing","Reading completed windows. Keep Vial closed.","Please wait for both halves to return to defaults.");
                        }
                    },Profile.Speed(rate).Mode);
                    var data=rows.Skip(1).Select(r=>r.Split(',')).ToArray();
                    Func<string,double> sum=k=>data.Sum(r=>double.Parse(r[16+Array.IndexOf(Fields.Names,k)]));
                    string reason=TrialChecks.Reason(data,rate,phase==0,focusLost,global::Capture.Rejected);
                    global::Capture.Rejected=reason.Length!=0;
                    message=reason;
                    saved=global::Capture.Save(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),label,rows,reason);
                    summary=String.Format("{0} baud    /    {1:F3} ms mean round trip    /    {2:N0} changes\n{3:N0} missed slots    /    {4:N0} link errors or timeouts",
                        rate,sum("RttSum_us")/Math.Max(1,sum("RttN"))/1000,sum("Consumed"),sum("Missed"),sum("Errors")+sum("Timeouts"));
                    ok=!global::Capture.Rejected;
                } finally {
                    Profile.Parse("--defaults").Apply(p,Thread.Sleep);
                    restore=false;
                }
            }
        } catch(Exception e) {ok=false;message=e.GetBaseException().Message;}
        Invoke((Action)delegate{
            measuring=false;running=false;
            if(ok)step++;
            title.Text=ok?"Run saved":restore?"Check the keyboard":"Run needs review";
            detail.Text=message!=""?message:summary;
            foot.Text=(saved==null?"":"Documents / "+Path.GetFileName(saved)+Environment.NewLine)+
                (restore?"Defaults unconfirmed. Release keys and reconnect USB before retrying.":
                 ok?"Defaults restored. Continue when ready.":"Check the link, workload and focus before repeating.");
            Next();
        });
    }
    [STAThread] static void Main(){Application.EnableVisualStyles();Application.Run(new SplitForm());}
}
