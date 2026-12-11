# Run from an interactive Windows desktop with both x64 configurations built.
# Keep the TreePie window unobscured. The hover check briefly moves and restores the pointer.
param([string]$BuildRoot = (Split-Path $PSScriptRoot), [string[]]$Configurations = @('Release','Debug'))
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot
$testRoot = (Resolve-Path (Join-Path $repo 'Debug')).Path
$scratch = Join-Path $testRoot ('watch-test-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($scratch) | Out-Null
$originalTemp = $env:TEMP
$originalTmp = $env:TMP
try {
$env:TEMP = $scratch
$env:TMP = $scratch
Add-Type @'
using System;
using System.IO;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
public class WatchSmoke {
  [DllImport("kernel32", CharSet=CharSet.Unicode, SetLastError=true)]
  static extern SafeFileHandle CreateFile(string path,uint access,uint share,IntPtr security,uint mode,uint flags,IntPtr template);
  public static bool Watched(string path) {
    using (var h=CreateFile(path,1,0,IntPtr.Zero,3,0x02000000,IntPtr.Zero)) {
      if (!h.IsInvalid) return false;
      var error=Marshal.GetLastWin32Error();
      if (error==32) return true;
      throw new Exception("Directory probe error "+error);
    }
  }
  [DllImport("user32", SetLastError=true)] public static extern IntPtr SendMessageTimeout(IntPtr w,uint m,IntPtr a,IntPtr b,uint flags,uint timeout,out IntPtr result);
  [DllImport("user32")] public static extern bool PostMessage(IntPtr w,uint m,IntPtr a,IntPtr b);
  [DllImport("user32")] public static extern bool UpdateWindow(IntPtr window);
  [DllImport("user32")] public static extern bool SetWindowPos(IntPtr w,IntPtr order,int x,int y,int width,int height,uint flags);
  [DllImport("dwmapi")] static extern int DwmFlush();
  [DllImport("user32",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr w,System.Text.StringBuilder name,int length);
  public static bool IsChartWindow(IntPtr window) {
    var name=new System.Text.StringBuilder(128);
    return GetClassName(window,name,name.Capacity)>0 && name.ToString()=="TreePie";
  }
  [StructLayout(LayoutKind.Sequential)] struct Rect { public int left,top,right,bottom; }
  [StructLayout(LayoutKind.Sequential)] struct Point { public int x,y; }
  [DllImport("user32")] static extern bool ClientToScreen(IntPtr w,ref Point point);
  [DllImport("user32")] static extern bool GetCursorPos(out Point point);
  [DllImport("user32")] static extern bool SetCursorPos(int x,int y);
  [DllImport("user32")] static extern bool GetClientRect(IntPtr w,out Rect rect);
  public static void ToggleWatch(IntPtr window) {
    Rect r;
    GetClientRect(window,out r);
    var point=new IntPtr(((r.bottom-12)<<16) | (r.right-50));
    IntPtr result;
    foreach (uint message in new uint[]{0x201,0x202})
      if (SendMessageTimeout(window,message,IntPtr.Zero,point,2,3000,out result)==IntPtr.Zero)
        throw new Exception("Watch toggle timed out");
  }
  [DllImport("user32")] static extern IntPtr GetDC(IntPtr w);
  [DllImport("user32")] static extern int ReleaseDC(IntPtr w,IntPtr dc);
  [DllImport("gdi32")] static extern uint GetPixel(IntPtr dc,int x,int y);
  public static uint[] SampleChart(IntPtr window) {
    Rect r;
    GetClientRect(window,out r);
    var dc=GetDC(window);
    var colors=new uint[120];
    try {
      for (int angle=0;angle<360;angle+=3) {
        double rad=angle*Math.PI/180;
        int radius=ChildRingRadius(r);
        colors[angle/3]=GetPixel(dc,r.right/2+(int)(radius*Math.Cos(rad)),r.bottom/2+(int)(radius*Math.Sin(rad)));
      }
    } finally { ReleaseDC(window,dc); }
    return colors;
  }
  // Sample the parent ring of the two-level fixture.
  static int ChildRingRadius(Rect rect) {
    double scale=Math.Min(Math.Min(rect.right,rect.bottom)/6.0, Math.Max(1,rect.bottom*0.5-52)/2.45);
    return (int)(1.6*scale);
  }
  public static int Difference(uint[] a,uint[] b) {
    int count=0;
    for (int i=0;i<a.Length;i++) if (a[i]!=b[i]) count++;
    return count;
  }
  public static void CheckHoverAndZoom(IntPtr window) {
    Rect rect;
    GetClientRect(window,out rect);
    int radius=ChildRingRadius(rect);
    int centerX=rect.right/2, centerY=rect.bottom/2;
    // Inside the first large child of this fixture, clockwise from twelve o'clock.
    var child=new IntPtr(((centerY-radius*3/4)<<16) | (centerX+radius/2));
    var center=new IntPtr((centerY<<16) | centerX);
    Action<uint,IntPtr> send=(message,position)=> {
      IntPtr reply;
      if (SendMessageTimeout(window,message,IntPtr.Zero,position,2,2000,out reply)==IntPtr.Zero)
        throw new Exception("Chart interaction timed out");
      UpdateWindow(window);
      DwmFlush();
    };
    Point origin=new Point(),previous;
    ClientToScreen(window,ref origin);
    GetCursorPos(out previous);
    Action<IntPtr> move=position=> {
      int packed=position.ToInt32();
      SetCursorPos(origin.x+(packed&65535),origin.y+(packed>>16));
      Thread.Sleep(120);
      send(0x200,position);
    };
    try {
      move(IntPtr.Zero);
      var baseline=SampleChart(window);
      // Sample inside the hub fill, below its two lines of text.
      var dc=GetDC(window);
      try {
        int x=centerX+radius/7, y=centerY+radius/3;
        uint normal=GetPixel(dc,x,y);
        move(center);
        uint hovered=GetPixel(dc,x,y);
        if (normal==0xffffffff || normal==hovered || hovered!=0x6622ae)
          throw new Exception(String.Format("Expected raspberry hub fill ({0:X6} to {1:X6})",normal,hovered));
        if (Difference(baseline,SampleChart(window))>3) throw new Exception("Hub hover recolored the outer ring");
        move(IntPtr.Zero);
        if (GetPixel(dc,x,y)!=normal) throw new Exception("Center hover did not clear");
      } finally { ReleaseDC(window,dc); }
      move(child);
      var selected=SampleChart(window);
      if (Array.IndexOf(selected,0x6622aeu)<0) throw new Exception("Sector did not use the raspberry fill");
      int highlighted=Difference(baseline,selected);
      if (highlighted<10) throw new Exception("Sector did not highlight: "+highlighted+" samples changed");
      // Hover the parent but measure the glow beyond its child's outer edge.
      double scale=Math.Min(Math.Min(rect.right,rect.bottom)/6.0, Math.Max(1,rect.bottom*0.5-52)/2.45);
      double edgeRadius=2.45*scale+2, angle=Math.Atan2(2,3);
      int glowX=centerX+(int)Math.Round(edgeRadius*Math.Sin(angle));
      int glowY=centerY-(int)Math.Round(edgeRadius*Math.Cos(angle));
      dc=GetDC(window);
      try {
        uint glow=GetPixel(dc,glowX,glowY);
        // The child's outer perimeter must remain opaque white over the glow.
        bool whiteEdge=false;
        for (int dy=-2;dy<=2;dy++)
          for (int dx=-2;dx<=2;dx++)
            whiteEdge |= GetPixel(dc,glowX-1+dx,glowY+2+dy)==0x00ffffff;
        if (!whiteEdge) throw new Exception("Glow obscured the descendant outline");
        int outerX=centerX+(int)Math.Round((edgeRadius+4)*Math.Sin(angle));
        int outerY=centerY-(int)Math.Round((edgeRadius+4)*Math.Cos(angle));
        uint outerGlow=GetPixel(dc,outerX,outerY);
        // Select the first visible branch at twelve o'clock and probe diagonally
        // past the outer arc and the straight side, inside their rounded join.
        move(new IntPtr(((centerY-radius)<<16) | (centerX+1)));
        int top=centerY-(int)Math.Round(2.45*scale);
        uint nearCorner=GetPixel(dc,centerX-2,top-2);
        uint farCorner=GetPixel(dc,centerX-4,top-4);
        move(IntPtr.Zero);
        int cornerCanvas=(int)(GetPixel(dc,centerX-4,top-4)>>8&255);
        if ((int)(nearCorner>>8&255)>=(int)(farCorner>>8&255) || (int)(farCorner>>8&255)>=cornerCanvas)
          throw new Exception("Glow did not fade around the descendant's outer corner");
        uint canvas=GetPixel(dc,glowX,glowY);
        int outerGreen=(int)(outerGlow>>8&255);
        if (outerGreen<=(int)(glow>>8&255) || outerGreen>=(int)(GetPixel(dc,outerX,outerY)>>8&255))
          throw new Exception("Glow did not fade outward between two and six pixels");
        if (glow==0xffffffff || canvas==0xffffffff || glow==0x6622ae ||
            ((int)(canvas>>8&255)-(int)(glow>>8&255))<12)
          throw new Exception(String.Format("Expected a fading raspberry edge ({0:X6} over {1:X6})",glow,canvas));
      } finally { ReleaseDC(window,dc); }
      if (Difference(baseline,SampleChart(window))>3) throw new Exception("Highlight did not clear");
      send(0x203,child);
      if (Difference(baseline,SampleChart(window))<10) throw new Exception("Double-click did not zoom");
      send(0x203,center);
      if (Difference(baseline,SampleChart(window))>3) throw new Exception("Root chart was not restored");
    } finally { SetCursorPos(previous.x,previous.y); }
  }
  public static Task<int> Churn(string folder) {
    return Task.Run(()=> {
      var timer=Stopwatch.StartNew();
      var path=Path.Combine(folder,"building.tmp");
      int cycles=0;
      do {File.WriteAllText(path,"build"); File.Delete(path); cycles++;} while(timer.ElapsedMilliseconds<6000);
      return cycles;
    });
  }
}
'@
function Test-Watcher($configuration, $fixture, [bool]$busy) {
    $appDir = [IO.Directory]::CreateDirectory((Join-Path $scratch $configuration))
    $exe = Join-Path $appDir.FullName 'TreePie.exe'
    Copy-Item (Join-Path $BuildRoot "$configuration/TreePie.exe") $exe -Force
    Copy-Item (Join-Path $repo 'installer/TreePie.portable') $appDir.FullName -Force
    if ([WatchSmoke]::Watched($fixture)) { throw 'Fixture already in use' }
    $writer = if ($busy) { [WatchSmoke]::Churn((Join-Path $fixture 'module-1')) }
    $app = $null
    try {
        $arguments = if ($busy) { '--watch', ('"' + $fixture + '"') } else { '"' + $fixture + '"' }
        $app = Start-Process -FilePath $exe -ArgumentList $arguments -PassThru
        $wait = [Diagnostics.Stopwatch]::StartNew()
        do {
            Start-Sleep -Milliseconds 50
            $app.Refresh()
            if ($app.HasExited -or $wait.ElapsedMilliseconds -gt 15000) {
                throw "No watcher after startup in $configuration"
            }
        } until ([WatchSmoke]::IsChartWindow($app.MainWindowHandle) -and [WatchSmoke]::Watched($fixture) -and
                 ($busy -or $app.MainWindowTitle.EndsWith($fixture)))
        $window = $app.MainWindowHandle
        if (![WatchSmoke]::SetWindowPos($window,[IntPtr](-1),48,48,1056,788,16)) { throw 'Could not position the test window' }
        if ($busy) {
            $max = 0
            $count = 0
            while (!$writer.IsCompleted) {
                $probe = [Diagnostics.Stopwatch]::StartNew()
                $reply = [IntPtr]::Zero
                if (![WatchSmoke]::SendMessageTimeout($window,0,[IntPtr]::Zero,[IntPtr]::Zero,2,1000,[ref]$reply)) {
                    throw 'Window heartbeat timed out'
                }
                $max = [Math]::Max([long]$max,$probe.ElapsedMilliseconds)
                if ($count -eq 16) { [void][WatchSmoke]::PostMessage($window,0x100,[IntPtr]116,[IntPtr]::Zero) }
                $count++
                Start-Sleep -Milliseconds 40
            }
            $cycles = $writer.GetAwaiter().GetResult()
            if ($count -le 16) { throw 'Churn ended before the rescan could be exercised' }
            "$configuration busy startup: $cycles create/delete cycles, $count window probes, worst ${max}ms"
        } else {
            Test-QuietRefresh $configuration $fixture $window
        }
        if (![WatchSmoke]::PostMessage($window,0x10,[IntPtr]::Zero,[IntPtr]::Zero)) { throw 'Could not post WM_CLOSE' }
        if (!$app.WaitForExit(3000)) { throw 'Window did not exit within three seconds of WM_CLOSE' }
        if ($app.ExitCode -ne 0) { throw "TreePie exited with code $($app.ExitCode)" }
    } finally {
        if ($app -and !$app.HasExited) { $app.Kill(); $app.WaitForExit() }
        if ($writer) { $writer.Wait() }
    }
}

function Test-QuietRefresh($configuration, $fixture, $window) {
    Start-Sleep -Milliseconds 500
    [WatchSmoke]::CheckHoverAndZoom($window)
    $before = [WatchSmoke]::SampleChart($window)
    $payload = Join-Path $fixture 'module-1/large.bin'
    [WatchSmoke]::ToggleWatch($window)
    if ([WatchSmoke]::Watched($fixture)) { throw 'Watch handle remained open after disabling watch' }
    [IO.File]::WriteAllBytes($payload, [byte[]]::new(1048576))
    Start-Sleep -Milliseconds 3200
    if ([WatchSmoke]::Difference($before,[WatchSmoke]::SampleChart($window)) -gt 3) { throw 'Chart changed while paused' }
    [WatchSmoke]::ToggleWatch($window)
    Start-Sleep -Milliseconds 3200
    $after = [WatchSmoke]::SampleChart($window)
    [IO.File]::Delete($payload)
    Start-Sleep -Milliseconds 3200
    $restored = [WatchSmoke]::SampleChart($window)
    $changed = [WatchSmoke]::Difference($before,$after)
    $residual = [WatchSmoke]::Difference($before,$restored)
    "$configuration quiet refresh: $changed of 120 chart samples changed, $residual differ after restoring file sizes"
    if ($changed -lt 40 -or $residual -gt 3) { throw 'Quiet refresh did not resize and restore the visible chart' }

    # Repeat the same size change during a burst, then wait for the chart to reach
    # the same geometry it reached during the quiet edit, without sending F5.
    $buildFile = Join-Path $fixture 'module-1/compile.tmp'
    foreach ($cycle in 1..128) {
        [IO.File]::WriteAllText($buildFile, 'compile')
        [IO.File]::Delete($buildFile)
    }
    [IO.File]::WriteAllBytes($payload, [byte[]]::new(1048576))
    $wait = [Diagnostics.Stopwatch]::StartNew()
    do {
        Start-Sleep -Milliseconds 250
        $reply = [IntPtr]::Zero
        if (![WatchSmoke]::SendMessageTimeout($window,0,[IntPtr]::Zero,[IntPtr]::Zero,2,1000,[ref]$reply)) {
            throw 'Window heartbeat timed out during automatic catch-up'
        }
        if ($wait.Elapsed.TotalSeconds -gt 60) { throw 'Chart did not catch up after the burst' }
        $difference = [WatchSmoke]::Difference($after,[WatchSmoke]::SampleChart($window))
    } while ($difference -gt 3)
    "$configuration recovered from the burst after $([int]$wait.Elapsed.TotalSeconds) seconds"
    [IO.File]::Delete($payload)
}

$fixture = Join-Path $scratch 'fixture'
foreach ($i in 1..512) {
    $child = [IO.Directory]::CreateDirectory((Join-Path $fixture "module-$i"))
    $bytes = if ($i -le 4) { 4096 * $i } else { 5 }
    $leaf = $child.CreateSubdirectory('leaf')
    [IO.File]::WriteAllBytes((Join-Path $leaf.FullName 'input.dat'), [byte[]]::new($bytes))
}
foreach ($configuration in $Configurations) {
    Test-Watcher $configuration $fixture $false
    Test-Watcher $configuration $fixture $true
}
} finally {
    $env:TEMP = $originalTemp
    $env:TMP = $originalTmp
    $resolvedScratch = (Resolve-Path -LiteralPath $scratch).Path
    if ((Split-Path $resolvedScratch) -eq $testRoot -and (Split-Path -Leaf $resolvedScratch) -match '^watch-test-[0-9a-f]{32}$') {
        Remove-Item -LiteralPath $resolvedScratch -Recurse -Force
    }
}
