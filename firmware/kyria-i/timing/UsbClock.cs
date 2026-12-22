// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.IO;
using System.Diagnostics;
using System.IO.Pipes;
using System.Threading.Tasks;

sealed class UsbClock : IDisposable {
    NamedPipeServerStream pipe;
    Process helper;
    BinaryReader input;
    public string Note="No USB timing";
    public long[] Ticks=new long[0];
    public void Open() {
        string id=Guid.NewGuid().ToString("N");
        pipe=new NamedPipeServerStream("KyriaTiming_"+id,PipeDirection.InOut,1,PipeTransmissionMode.Byte,PipeOptions.Asynchronous);
        var connect=pipe.BeginWaitForConnection(null,null);
        var info=new ProcessStartInfo(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"KyriaGamingUSB.exe"),id) {
            UseShellExecute=true,Verb="runas",WindowStyle=ProcessWindowStyle.Hidden
        };
        helper=Process.Start(info);
        if(!connect.AsyncWaitHandle.WaitOne(9000))throw new IOException("USB clock connection timed out");
        pipe.EndWaitForConnection(connect);
        input=new BinaryReader(pipe);
        int rc=ReadCode();
        if(rc!=0)throw new IOException("USB tracing unavailable, error "+rc);
        Note="USB timing connected";
    }
    int ReadCode() {
        Task<int> task=Task.Factory.StartNew(()=>input.ReadInt32());
        if(!task.Wait(6000))throw new IOException("USB helper timed out");
        return task.Result;
    }
    void Command(char op,int ack) {
        pipe.WriteByte((byte)op);
        pipe.Flush();
        if(ack!=0 && ReadCode()!=ack)throw new IOException("USB clock protocol error");
    }
    public void Mark(Protocol p) {
        Command('B',1);
        for(int i=0;i<40;i++)p.Latest(0);
        Command('E',2);
    }
    public void Finish() {
        Command('F',0);
        int total=ReadCode(),lost=input.ReadInt32(),devices=input.ReadInt32(),pipes=input.ReadInt32();
        int sent=input.ReadInt32(),returned=input.ReadInt32(),n=input.ReadInt32();
        Note=String.Format("UCX completion metadata {0}, losses {1}, candidate devices {2}, controller pipes {3}, marker {4}/{5}, IN events {6}",total,lost,devices,pipes,sent,returned,n);
        if(n<0||n>512||lost!=0||devices!=1||pipes!=1||sent!=40||returned!=40)return;
        long[] ticks=new long[n];
        for(int i=0;i<n;i++)ticks[i]=input.ReadInt64();
        Ticks=ticks;
    }
    public void Dispose() {
        if(pipe!=null){pipe.Dispose();pipe=null;}
        if(helper!=null){helper.WaitForExit(3500);helper.Dispose();helper=null;}
    }
}
