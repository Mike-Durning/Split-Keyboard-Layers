// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;

sealed class HostEvents {
    [StructLayout(LayoutKind.Sequential)] struct Registration {
        public ushort Page,Usage;
        public uint Flags;
        public IntPtr Window;
    }
    [StructLayout(LayoutKind.Sequential)] struct DeviceEntry {public IntPtr Device; public uint Type;}
    [DllImport("user32.dll")]static extern bool RegisterRawInputDevices(Registration[] items,uint count,uint size);
    [DllImport("user32.dll")]static extern uint GetRawInputData(IntPtr handle,uint cmd,[Out] byte[] data,ref uint size,uint hdr);
    [DllImport("user32.dll")]static extern uint GetRawInputDeviceList([Out] DeviceEntry[] devices,ref uint n,uint size);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)]static extern uint GetRawInputDeviceInfoW(IntPtr h,uint cmd,[In,Out] byte[] info,ref uint size);
    [DllImport("user32.dll")]static extern IntPtr GetForegroundWindow();
    readonly IntPtr hwnd,device;
    readonly byte[] buffer=new byte[4096];
    public bool Active,LostFocus;
    public int Invalid,Batched;
    public long Begin,End;
    public readonly PadEdges Edges=new PadEdges();
    struct Observation {public long Raw,Action; public Edge Kind;}
    readonly List<Observation> seen=new List<Observation>(512);
    public static IntPtr Find(){
        uint n=0,size=(uint)Marshal.SizeOf(typeof(DeviceEntry));
        if(GetRawInputDeviceList(null,ref n,size)!=0)throw new IOException("Cannot enumerate raw devices");
        DeviceEntry[] all=new DeviceEntry[n+8];
        n=(uint)all.Length;
        uint count=GetRawInputDeviceList(all,ref n,size);
        if(count>all.Length)throw new IOException("Device list changed");
        IntPtr found=IntPtr.Zero;
        for(int i=0;i<count;i++){
            if(all[i].Type!=2)continue;
            byte[] info=new byte[32];info[0]=32;
            uint len=32;
            if(GetRawInputDeviceInfoW(all[i].Device,0x2000000b,info,ref len)==uint.MaxValue)continue;
            if(BitConverter.ToUInt32(info,8)!=0x8d1d || BitConverter.ToUInt32(info,12)!=0xcf44 ||
               BitConverter.ToUInt16(info,20)!=1 || BitConverter.ToUInt16(info,22)!=4)continue;
            if(found!=IntPtr.Zero)throw new IOException("Multiple matching devices");
            found=all[i].Device;
        }
        if(found==IntPtr.Zero)throw new IOException("Kyria joystick missing in Raw Input");
        return found;
    }
    public HostEvents(IntPtr window){
        hwnd=window;device=Find();
        var reg=new Registration{Page=1,Usage=4,Flags=0,Window=window};
        if(!RegisterRawInputDevices(new[]{reg},1,(uint)Marshal.SizeOf(reg)))
            throw new IOException("Foreground registration failed");
    }
    public void Receive(IntPtr w,IntPtr l,long time){
        if(w!=IntPtr.Zero || GetForegroundWindow()!=hwnd){LostFocus=true;return;}
        uint len=(uint)buffer.Length;
        uint bytes=GetRawInputData(l,0x10000003,buffer,ref len,24);
        if(bytes>buffer.Length || bytes<41 || BitConverter.ToUInt32(buffer,0)!=2){Invalid++;return;}
        if(BitConverter.ToInt64(buffer,8)!=device.ToInt64())return;
        int stride=BitConverter.ToInt32(buffer,24), n=BitConverter.ToInt32(buffer,28);
        if(stride<9 || stride>64 || n<1 || n>128 || (32+n*stride)>bytes){Invalid++;return;}
        if(n!=1)Batched++;
        for(int i=0;i<n;i++) {
            Edge kind=Edges.Consume(buffer,32+i*stride);
            long action=Stopwatch.GetTimestamp();
            seen.Add(new Observation{Raw=time,Action=action,Kind=kind});
        }
    }
    public bool Valid(UsbClock usb,int count) {
        return Invalid==0 && Batched==0 && !LostFocus && Edges.Other==0 && Edges.Neutral &&
               seen.Count==count && usb.Ticks.Count(x=>x>=Begin && x<=End)==count;
    }
    public void Save(string path,UsbClock usb) {
        using(var file=new StreamWriter(Path.Combine(path,"host.csv"))){
            file.WriteLine("Stage,RelativeTicks,Frequency");
            foreach(long tick in usb.Ticks.Where(x=>x>=Begin && x<=End))
                file.WriteLine("HostUSB,{0},{1}",tick-Begin,Stopwatch.Frequency);
            foreach(var e in seen){
                file.WriteLine("Raw{0},{1},{2}",e.Kind,e.Raw-Begin,Stopwatch.Frequency);
                file.WriteLine("Action{0},{1},{2}",e.Kind,e.Action-Begin,Stopwatch.Frequency);
            }
        }
        File.WriteAllText(Path.Combine(path,"conditions.txt"),String.Format(
            "Invalid={0}\nFocusLost={1}\nLeft={2}\nRight={3}\nOther={4}\nBatched={5}\nDuration_ms={6:F2}\n{7}\n",
            Invalid,LostFocus,Edges.Left,Edges.Right,Edges.Other,Batched,(End-Begin)*1000.0/Stopwatch.Frequency,usb.Note));
    }
}
