// SPDX-License-Identifier: GPL-2.0-or-later
using System;
sealed class Check{
    static void Assert(bool ok){if(!ok)throw new Exception("Mismatch");}
    static void Main(string[] args){
        if(args.Length>0 && args[0]=="--preflight") {
            Assert(HostEvents.Find()!=IntPtr.Zero);
            Console.WriteLine("One matching Kyria desktop joystick present. VID 8D1D, PID CF44, page 1, usage 4.");
            return;
        }
        Fixture.Test();
        foreach(int n in new[]{9,32}){
            var report=new byte[32+n];report[32]=7;
            var edges=new PadEdges();
            for(int i=0;i<20;i++){
                if(i%3==0)report[34]=127;
                else report[33]=(byte)((i%2==0)?127:129);
                Assert(edges.Consume(report,32)==Edge.LeftDown);
                report[33]=report[34]=0;
                Assert(edges.Consume(report,32)==Edge.LeftUp);
            }
            Assert(!edges.Complete && edges.Left==20 && edges.Other==0);
            for(int i=0;i<20;i++){
                report[39]=1;
                Assert(edges.Consume(report,32)==Edge.RightDown);
                report[39]=0;
                Assert(edges.Consume(report,32)==Edge.RightUp);
            }
            Assert(edges.Complete && edges.Right==20 && edges.Other==0);
            report[33]=127;report[39]=1;Assert(edges.Consume(report,32)==Edge.Other);
            report[32]=6;Assert(edges.Consume(report,32)==Edge.Other);
        }
        var profile=Profile.Parse("--gaming","detail");
        Assert(profile.Mode==64 && profile.Options[0]==21 && profile.Options[1]==5 && profile.Options[2]==5);
        Console.WriteLine("Both sides, three directions, button, overlap rejection, report ID, 9/32 byte records and Gaming Mode options passed");
    }
}
