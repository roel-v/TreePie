Add-Type @'
using System;
using System.Runtime.InteropServices;
public class CacheProbe {
    [StructLayout(LayoutKind.Sequential)] public struct Rect {public int left,top,right,bottom;}
    [DllImport("user32")] public static extern bool GetClientRect(IntPtr w,out Rect rect);
    [DllImport("kernel32")] public static extern long GetTickCount64();
    [DllImport("user32")] public static extern bool SetWindowPos(IntPtr w,IntPtr after,int x,int y,int cx,int cy,uint flags);
    [DllImport("user32",CharSet=CharSet.Unicode)] public static extern IntPtr GetProp(IntPtr w,string key);
    [DllImport("user32")] public static extern IntPtr SendMessageTimeout(IntPtr w,uint m,IntPtr wp,IntPtr lp,
        uint flags,uint timeout,out IntPtr result);
    public static void Key(IntPtr w,int key) {
        IntPtr reply;
        if(SendMessageTimeout(w,256,new IntPtr(key),IntPtr.Zero,2,10000,out reply)==IntPtr.Zero)
            throw new Exception("Key message timed out");
    }
    public static void Send(IntPtr w,uint m,int pos) {
        IntPtr reply;
        if(SendMessageTimeout(w,m,IntPtr.Zero,new IntPtr(pos),2,10000,out reply)==IntPtr.Zero)
            throw new Exception("Window did not respond to "+m);
    }
}
'@
