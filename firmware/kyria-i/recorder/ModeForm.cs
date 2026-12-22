// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Drawing;
using System.Linq;
using System.Threading;
using System.Globalization;
using System.Windows.Forms;

sealed class ModeForm : Form {
    readonly Color ink=Color.FromArgb(25,42,62), teal=Color.FromArgb(4,105,95);
    readonly Label headline,detail,foot;
    readonly string pairId=DateTime.Now.ToString("yyyyMMdd-HHmmss");
    int off,on;
    bool busy;
    Label Line(int y,int h,int pt,string text,bool bold=false) {
        var l=new Label{Bounds=new Rectangle(26,y,606,h),Text=text,
            Font=new Font("Segoe UI",pt,bold?FontStyle.Bold:FontStyle.Regular),
            ForeColor=ink,TextAlign=ContentAlignment.MiddleLeft};
        Controls.Add(l);return l;
    }
    void Choice(int x,int y,int w,string title,string cmd,bool primary=false) {
        var button=new Button{Bounds=new Rectangle(x,y,w,48),Text=title,FlatStyle=FlatStyle.Flat,
            TabStop=false,BackColor=primary?teal:Color.White,ForeColor=primary?Color.White:ink,
            Font=new Font("Segoe UI",11,FontStyle.Bold)};
        button.Click+=delegate{Begin(cmd);};
        Controls.Add(button);
    }
    ModeForm(bool trials) {
        Text="Kyria I";
        StartPosition=FormStartPosition.CenterScreen;
        FormBorderStyle=FormBorderStyle.FixedDialog;
        MaximizeBox=false;
        BackColor=Color.White;
        AutoScaleDimensions=new SizeF(96,96);
        AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(660,trials?456:323);
        Line(16,25,10,"KYRIA I     /     SESSION MODE",true).ForeColor=teal;
        headline=Line(45,48,20,"Choose a mode",true);
        detail=Line(93,69,11,"Close Vial and release all keys. The controller uses physical switches. Keyboard restores your Vial layout. Use the mouse to switch back.");
        Choice(26,172,150,"Keyboard","--defaults",true);
        Choice(186,172,275,"Gaming Controller · "+Installed.Names[0],"--gaming");
        Choice(471,172,162,"Check mode","--status");
        if(trials){
            Line(241,30,11,"Optional 11-second trials    /    USB on the left",true);
            Choice(26,281,295,"Test without reactivation","--control-test");
            Choice(337,281,296,"Test with reactivation","--gaming-test");
        }
        foot=Line(trials?348:233,78,10,trials?
            "Each test restores Keyboard and saves counters in Documents / Kyria-I.":
            "Closing this window keeps your selection. Reopen it to switch back. A power cycle always starts in Keyboard.");
        FormClosing+=delegate(object s,FormClosingEventArgs e){
            if(busy && e.CloseReason==CloseReason.UserClosing)e.Cancel=true;
        };
    }
    void ShowStep(string title,string text,string note) {
        Invoke((Action)delegate{headline.Text=title;detail.Text=text;foot.Text=note;});
    }
    void Begin(string cmd) {
        if(busy)return;
        busy=true;
        foreach(Button b in Controls.OfType<Button>())b.Enabled=false;
        headline.Text="Checking the keyboard";
        detail.Text="Keep the keys released while the profile is confirmed.";
        new Thread(()=>Run(cmd)){IsBackground=true}.Start();
    }
    void Run(string cmd) {
        Thread.CurrentThread.CurrentCulture=CultureInfo.InvariantCulture;
        try {
            using(var device=new Device()) {
                var p=new Protocol(device,Thread.Sleep);
                if(cmd=="--defaults") {
                    p.Typing();
                    ShowStep("Typing restored","The USB half accepted the default typing profile.","Release any keys held during exit before using them again.");
                } else if(cmd.EndsWith("-test")) Trial(p,cmd=="--gaming-test");
                else {
                    if(cmd=="--gaming")Profile.Parse(cmd).Apply(p,Thread.Sleep);
                    var s=global::Capture.Check(p)[0];
                    bool pad=(s.V[67]&16)!=0;
                    int index=Array.IndexOf(Installed.Ids,p.Selected());
                    if(pad && index<0)throw new IOException("Unknown profile. Check the tool version.");
                    ShowStep(pad?"Controller · "+Installed.Names[index]:"Keyboard active",
                        s.Side+" USB    /    "+s.V[55]+" baud    /    "+(pad?((s.V[67]&4)!=0?"Horizontal reactivation":"Opposites neutral"):"Typing"),
                        "This mode lasts until you return to typing or cycle power. The primary OLED shows the active game.");
                }
            }
        } catch(Exception ex) {
            ShowStep("Check the keyboard",ex.GetBaseException().Message,
                "If the mode is uncertain, choose Keyboard. If needed, disconnect and reconnect USB with all keys released.");
        } finally {
            Invoke((Action)delegate{busy=false;foreach(Button b in Controls.OfType<Button>())b.Enabled=true;});
        }
    }
    void Trial(Protocol p,bool priority) {
        var first=global::Capture.Check(p);
        if(first[0].Side!="Left" || first.Any(s=>s.Mode!=64 || s.V[66]!=0 || s.V[62]!=1))
            throw new IOException("Start in default typing mode with USB on the left and both halves linked.");
        var profile=Profile.Parse(priority?"--gaming":"--control","detail");
        int count=1+(priority?on:off), remaining=11;
        string label=(priority?"ssbm":"pair")+"-short-"+pairId+"-"+count;
        string folder=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"Kyria-I");
        Directory.CreateDirectory(folder);
        string saved;
        bool valid;
        try {
            profile.Apply(p,Thread.Sleep);
            var rows=global::Capture.Run(p,label,delegate(int ms) {
                ShowStep(remaining+" seconds left","Hold Left and tap Right, then mirror. Tap A on the right thumb during both sequences.",
                    "Use the same movements in both trials. The recorder saves timing counters only.");
                Thread.Sleep(ms);
                if(--remaining==0)ShowStep("Release all keys","Reading both halves and returning to typing.","Please wait.");
            },64,8,profile.Options[0]);
            var usb=rows.Skip(1).Select(r=>r.Split(',')).Where(r=>r[3]=="USB").ToArray();
            Func<string,long> sum=k=>usb.Sum(r=>long.Parse(r[16+Array.IndexOf(Fields.Names,k)]));
            valid=!global::Capture.Rejected && sum("Reports")>0 && sum("RemoteReports")>0 && (!priority || sum("Reversals")>0);
            global::Capture.Rejected=!valid;
            saved=global::Capture.Save(folder,label,rows,valid?"":"Check counters, both hands and reversals.");
            if(priority)on++;else off++;
        } finally { p.Typing(); }
        ShowStep(valid?"Trial saved":"Trial flagged","Typing restored. Run the corresponding trial here to pair the two recordings.",
            "Documents / Kyria-I / "+Path.GetFileName(saved));
    }
    [STAThread] static void Main(string[] args){Application.EnableVisualStyles();Application.Run(new ModeForm(args.Length==1 && args[0]=="--trials"));}
}
