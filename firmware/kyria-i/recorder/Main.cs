// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Globalization;
using System.Threading;

class Recorder {
    static int Main(string[] args) {
        Thread.CurrentThread.CurrentCulture=CultureInfo.InvariantCulture;
        bool interactive=args.Length==0;
        try {
            Console.WriteLine("Kyria I  |  Buffered recorder\nClose Vial first. No key contents are recorded.");
            if(interactive) {
                Console.Write("Run label (for example idle-1 or rapid-1), or Enter to exit: ");
                string label=Console.ReadLine();
                if(String.IsNullOrWhiteSpace(label)) return 0;
                args=new[]{label};
            }
            bool probe=args.Length==1 && args[0]=="--probe-i";
            bool status=probe || (args.Length==1 && args[0]=="--status");
            Profile mode=(!status && (args.Length!=1 || args[0].StartsWith("--")))?Profile.Parse(args):null;
            using(var device=new Device()) {
                var p=new Protocol(device,Thread.Sleep);
                if(status || mode!=null) {
                    if(probe) {
                        p.RequireGamingPair();
                        var health=p.TimingPage(3,0);
                        Console.WriteLine("Both Kyria I signatures verified. Hardware turnarounds on USB side since boot: "+
                            BitConverter.ToUInt32(health,0));
                    }
                    if(mode!=null && args[0]=="--defaults") {
                        p.Typing();
                        Console.WriteLine("USB half acknowledged typing mode.");
                        return 0;
                    }
                    if(mode!=null)mode.Apply(p,Thread.Sleep);
                    var pair=Capture.Check(p);
                    foreach(var s in pair) s.Print();
                    return 0;
                }
                var csv=Capture.Run(p,args[0],Thread.Sleep);
                string folder=Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
                Capture.Save(folder,args[0],csv);
                if(Capture.Rejected)return 2;
            }
            return 0;
        } catch(Exception ex) {
            Console.Error.WriteLine(ex.GetBaseException().Message);
            return 1;
        } finally {
            if(interactive) { Console.WriteLine("Press Enter to close."); Console.ReadLine(); }
        }
    }
}
