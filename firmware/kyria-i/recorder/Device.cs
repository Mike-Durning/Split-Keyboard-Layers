// SPDX-License-Identifier: GPL-2.0-or-later
// HID access adapted from Kyria Timing B.
using System;
using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
using System.Threading.Tasks;

sealed class Device : IDisposable, IPort {
    [DllImport("hid.dll")] static extern void HidD_GetHidGuid(out Guid guid);
    [DllImport("hid.dll")] static extern bool HidD_GetPreparsedData(SafeFileHandle h, out IntPtr p);
    [DllImport("hid.dll")] static extern bool HidD_FreePreparsedData(IntPtr p);
    [DllImport("hid.dll")] static extern int HidP_GetCaps(IntPtr p, [Out] ushort[] caps);
    [DllImport("cfgmgr32.dll", CharSet=CharSet.Unicode)]
    static extern int CM_Get_Device_Interface_List_SizeW(out uint size, ref Guid guid, string id, uint flags);
    [DllImport("cfgmgr32.dll", CharSet=CharSet.Unicode)]
    static extern int CM_Get_Device_Interface_ListW(ref Guid guid, string id, [Out] char[] list, uint size, uint flags);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern SafeFileHandle CreateFileW(string path,uint access,uint share,IntPtr security,uint mode,uint flags,IntPtr template);
    [DllImport("kernel32.dll")] static extern bool CancelIoEx(SafeFileHandle f,IntPtr op);

    readonly FileStream stream;
    public Device() {
        Guid g; uint size; HidD_GetHidGuid(out g);
        if (CM_Get_Device_Interface_List_SizeW(out size,ref g,null,0)!=0) throw new IOException("Cannot enumerate USB devices.");
        char[] list=new char[size];
        if(CM_Get_Device_Interface_ListW(ref g,null,list,size,0)!=0) throw new IOException("Device list changed. Retry.");
        foreach(string path in new string(list).Split('\0')) {
            if(path.IndexOf("vid_8d1d&pid_cf44&mi_01#",StringComparison.OrdinalIgnoreCase)<0) continue;
            var h=CreateFileW(path,0xC0000000,3,IntPtr.Zero,3,0x40000000,IntPtr.Zero);
            if(h.IsInvalid){h.Dispose();continue;}
            IntPtr p; ushort[] caps=new ushort[32];
            if(HidD_GetPreparsedData(h,out p)) {
                try {
                    if(HidP_GetCaps(p,caps)>=0 && caps[0]==0x61 && caps[1]==0xff60 && caps[2]==33 && caps[3]==33) {
                        stream=new FileStream(h,FileAccess.ReadWrite,1,true);
                        return;
                    }
                } finally {HidD_FreePreparsedData(p);}
            }
            h.Dispose();
        }
        throw new IOException("No available Kyria rev3 Vial interface. Close Vial and check the USB connection.");
    }

    void Wait(Task task) {
        if(task.Wait(1200)) return;
        CancelIoEx(stream.SafeFileHandle,IntPtr.Zero);
        throw new IOException("HID timeout. Close Vial, check both halves, then retry.");
    }

    public byte[] Exchange(byte[] request) {
        var reply = new byte[33];
        Wait(stream.WriteAsync(request,0,33));
        var read=stream.ReadAsync(reply,0,33);
        Wait(read);
        if(read.Result!=33) throw new IOException("Short report. Close Vial and reconnect the keyboard.");
        return reply;
    }
    public void Dispose(){stream.Dispose();}
}
