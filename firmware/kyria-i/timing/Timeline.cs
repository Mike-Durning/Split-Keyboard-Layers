// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.Collections.Generic;
using System.IO;

// Local-only, after the timed gate. Each event contains durations and
// edge class only. The 32-bit sequence detects stale or overwritten slots.
static class Timeline {
    public static uint Begin(Protocol p) {
        var page=p.TimingPage(0,0);
        if(BitConverter.ToUInt32(page,0)!=Installed.Signature || BitConverter.ToUInt32(page,16)!=256 ||
           BitConverter.ToUInt32(page,20)!=1)throw new IOException("Expected Kyria I timing protocol.");
        return BitConverter.ToUInt32(page,4);
    }
    // Two primary snapshots bracket the gate. Never request HID pages during it.
    public static uint[] Snapshot(Protocol p) {
        var bytes=p.TimingPage(3,0);
        uint[] data=new uint[6];
        for(int i=0;i<data.Length;i++)data[i]=BitConverter.ToUInt32(bytes,4*i);
        return data;
    }
    public static void SaveHandoffs(string dir,uint[] before,uint[] after) {
        var change=new uint[6];
        for(int i=0;i<6;i++)change[i]=unchecked(after[i]-before[i]);
        change[4]=after[4]; // high water since boot, never subtract peaks
        File.WriteAllLines(Path.Combine(dir,"handoffs.csv"),new[]{
            "Stage,Completed,AtLeast32_us,AtLeast64_us,BufferedReplies,BootPeak_us,TxAborts",
            "Before,"+String.Join(",",before),"After,"+String.Join(",",after),
            "Interval,"+String.Join(",",change)
        });
    }
    public static int Save(Protocol p,uint before,string dir) {
        uint count=unchecked(Begin(p)-before);
        if(count==0 || count>256)throw new IOException("Missing or overwritten controller timings.");
        var lines=new List<string>{
            "Sequence,Done_us,Transit_us,Take_us,Prepare_us,Post_us,Launch_us,USBFrames,Flags"
        };
        for(uint i=1;i<=count;i++){
            uint id=unchecked(before+i);
            byte[] data=p.TimingPage(1,(int)(id&65535));
            if(BitConverter.ToUInt32(data,0)!=id)throw new IOException("Stale controller sequence.");
            var row=new List<uint>{id,BitConverter.ToUInt32(data,4),BitConverter.ToUInt32(data,8)};
            for(int j=12;j<24;j+=2)row.Add(BitConverter.ToUInt16(data,j));
            lines.Add(String.Join(",",row));
        }
        File.WriteAllLines(Path.Combine(dir,"device-events.csv"),lines);
        return (int)count;
    }
}
