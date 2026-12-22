// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.Drawing;
using System.IO;
using System.Windows.Forms;
using System.Threading;
using System.Diagnostics;
using System.Globalization;

sealed class TimingForm:Form {
    Label heading,detail,foot,orientation;
    HostEvents events;
    Session test;
    readonly string folder;
    readonly System.Windows.Forms.Timer timer=new System.Windows.Forms.Timer{Interval=40};
    long released;
    bool finished;
    readonly bool rightOnly;
    bool Complete { get { return rightOnly ? events.Edges.Right>=PadEdges.Goal && events.Edges.Neutral : events.Edges.Complete; } }
    Label Line(int y,int height,int pt,bool bold=false){
        var l=new Label{Bounds=new Rectangle(30,y,580,height),TextAlign=ContentAlignment.MiddleCenter,
            ForeColor=Color.FromArgb(24,38,61),Font=new Font("Segoe UI",pt,bold?FontStyle.Bold:FontStyle.Regular)};
        Controls.Add(l);return l;
    }
    TimingForm(string output,bool right){
        rightOnly=right;
        folder=output;
        Text="Kyria   /   Gaming Mode timing";
        StartPosition=FormStartPosition.CenterScreen;
        FormBorderStyle=FormBorderStyle.FixedDialog;
        MaximizeBox=false;MinimizeBox=false;BackColor=Color.White;
        AutoScaleDimensions=new SizeF(96,96);AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(640,320);
        orientation=Line(18,25,11,true);orientation.Text="GAMING CONTROLLER";
        heading=Line(48,76,24,true);
        detail=Line(129,92,13);
        foot=Line(233,65,11);foot.ForeColor=Color.DimGray;
        foot.Text="Only timings are saved. Keep this window in focus.\nNo other typing during the test.";
        heading.Text="Checking the keyboard";
        Shown+=delegate {
            try{events=new HostEvents(Handle);}catch(Exception ex){
                File.WriteAllText(Path.Combine(folder,"progress.txt"),"Error "+ex.Message);
                finished=true;Close();return;
            }
            test=new Session(folder,events,Status,Gate);
            new Thread(()=>{test.Run();Invoke((Action)Finish);}){IsBackground=false}.Start();
        };
        timer.Tick+=delegate{
            if(!events.Active)return;
            RefreshPrompt();
            if(Complete && released>0 && Stopwatch.GetTimestamp()-released>Stopwatch.Frequency/2){
                events.Active=false;test.Done.Set();timer.Stop();
            }
        };
        Deactivate+=delegate{if(events!=null && events.Active)events.LostFocus=true;};
        FormClosing+=delegate(object sender,FormClosingEventArgs e){
            if(!finished && test!=null && e.CloseReason==CloseReason.UserClosing){
                e.Cancel=true;test.Done.Set();detail.Text="Finishing the test and restoring the keyboard.";
            }
        };
    }
    void Status(string title,string note){
        Invoke((Action)delegate{heading.Text=title;detail.Text=note;});
    }
    void Gate(bool start){
        Invoke((Action)delegate {
            if(start){
                orientation.Text="GAMING CONTROLLER     /     "+test.Primary.ToUpperInvariant()+" USB";
                Activate();Focus();heading.ForeColor=Color.FromArgb(0,107,88);
                RefreshPrompt();
                foot.Text="Tap at a comfortable rhythm. Release fully each time.\nNo need to wait between taps. Keep this window focused.";
                events.Begin=Stopwatch.GetTimestamp();
                events.Active=true;timer.Start();
            }else{events.End=Stopwatch.GetTimestamp();events.Active=false;timer.Stop();}
        });
    }
    int display=-1,shown=-1;
    void RefreshPrompt(){
        var e=events.Edges;
        bool rightFirst=rightOnly || test.Primary=="Right";
        int stage=rightFirst?(e.Right<PadEdges.Goal?1:!rightOnly && e.Left<PadEdges.Goal?0:2):
            (e.Left<PadEdges.Goal?0:e.Right<PadEdges.Goal?1:2);
        int count=stage==0?e.Left:e.Right;
        if(display==stage && count==shown)return;
        if(display!=stage){
            detail.Text=stage==0?"Tap the main stick LEFT switch repeatedly.\nLeft half, middle row, third switch from the far left.":
                stage==1?"Tap the right thumb attack switch repeatedly.\nUse the physical right Space position.":
                "Release all switches. Recording complete.";
            heading.ForeColor=stage==1?Color.FromArgb(16,78,151):Color.FromArgb(0,107,88);
        }
        display=stage; shown=count;
        heading.Text=stage==2?"Done. Stop tapping.":(stage==0?"Left hand    ":"Right thumb    ")+count+" / "+PadEdges.Goal;
    }
    protected override void WndProc(ref Message m) {
        if(m.Msg==0xff && events!=null && events.Active) {
            long t=Stopwatch.GetTimestamp();
            events.Receive(m.WParam,m.LParam,t);
            if(Complete)released=t;
        }
        base.WndProc(ref m);
    }
    void Finish(){
        finished=true;
        string progress=File.ReadAllText(Path.Combine(folder,"progress.txt"));
        if(progress.EndsWith("Complete"+Environment.NewLine)){
            heading.Text=(events.Edges.Left+events.Edges.Right)+" taps saved";
            detail.Text="Typing defaults confirmed on both halves.";
        }
        foot.Text="Closing automatically.";
        var close=new System.Windows.Forms.Timer{Interval=2300};
        close.Tick+=delegate{close.Stop();Close();};close.Start();
    }
    [STAThread] static void Main(string[] args){
        Thread.CurrentThread.CurrentCulture=CultureInfo.InvariantCulture;
        if(args.Length==0){
            string folder=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                "Kyria-I","timing-"+DateTime.Now.ToString("yyyyMMdd-HHmmss-fff"));
            Directory.CreateDirectory(folder);
            args=new[]{folder};
        }
        if((args.Length!=1 && (args.Length!=2 || args[1]!="--right")) || !Directory.Exists(args[0]) || File.Exists(Path.Combine(args[0],"progress.txt")))return;
        Application.EnableVisualStyles();Application.Run(new TimingForm(args[0],args.Length==2));
    }
}
