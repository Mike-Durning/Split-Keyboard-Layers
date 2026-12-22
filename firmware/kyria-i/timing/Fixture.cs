// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;

sealed class Fixture : IPort {
    public uint Serial;
    public bool Stale,OldPeer;
    bool pending;
    public byte[] Exchange(byte[] request){
        if(request[4]!=5 || request[3]!=6)throw new Exception("Expected read-only timing request.");
        var b=(byte[])request.Clone();
        b[4]=131;
        if(b[7]==2){
            if(!pending){pending=true;b[4]=64;return b;}
            pending=false;b[4]=129;
            if(OldPeer)return b;
        }
        if(b[7]==0 || b[7]==2) {
            Array.Copy(BitConverter.GetBytes(Installed.Signature),0,b,9,4);
            Array.Copy(BitConverter.GetBytes(Serial),0,b,13,4);
            b[26]=1;b[29]=1;
        } else if(b[7]==3) {
            uint[] words={Serial,54,23,4,79,1};
            Buffer.BlockCopy(words,0,b,9,24);
        } else {
            uint id=BitConverter.ToUInt16(request,5);
            if(id>Serial)id+=0xffff0000;
            if(Stale)id++;
            Array.Copy(BitConverter.GetBytes(id),0,b,9,4);
            b[13]=210;b[17]=75;b[21]=18;b[23]=30;b[25]=40;b[27]=42;b[29]=1;b[31]=4;
        }
        return b;
    }
    public static void Test(){
        var fixture=new Fixture{Serial=UInt32.MaxValue-1};
        var parser=new Protocol(fixture,ms=>{if(ms!=3)throw new Exception("Unexpected sleep");});
        parser.RequireGamingPair();
        fixture.OldPeer=true;
        try {parser.RequireGamingPair();throw new Exception("Accepted old remote");}catch(IOException){}
        uint first=Timeline.Begin(parser);
        var before=Timeline.Snapshot(parser);
        fixture.Serial=1;
        var after=Timeline.Snapshot(parser);
        Timeline.SaveHandoffs(".",before,after);
        if(File.ReadAllLines("handoffs.csv")[3]!="Interval,3,0,0,0,79,0")
            throw new Exception("Handoff snapshot mismatch");
        string file="device-events.csv";
        if(Timeline.Save(parser,first,".")!=3)throw new Exception("Counter rollover.");
        var lines=File.ReadAllLines(file);
        if(lines.Length!=4 || lines[1]!="4294967295,210,75,18,30,40,42,1,4" ||
           lines[2]!="0,210,75,18,30,40,42,1,4")throw new Exception("Event layout.");
        fixture.Stale=true;
        try {Timeline.Save(parser,first,".");throw new Exception("Accepted stale ID");}catch(IOException){}
        try {Timeline.Save(parser,100,".");throw new Exception("Accepted overwrite");}catch(IOException){}
        Console.WriteLine("Read-only timing pages, sequence rollover, bad slots and 24-byte layout passed");
    }
}
