# Run from an interactive Windows desktop with both x64 configurations built.
# Keep the TreePie window unobscured while the test samples the second ring.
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
  [DllImport("user32",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr w,System.Text.StringBuilder name,int length);
  public static bool IsChartWindow(IntPtr window) {
    var name=new System.Text.StringBuilder(128);
    return GetClassName(window,name,name.Capacity)>0 && name.ToString()=="TreePie";
  }
  [StructLayout(LayoutKind.Sequential)] struct Rect { public int left,top,right,bottom; }
  [DllImport("user32")] static extern bool GetClientRect(IntPtr w,out Rect rect);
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
        int radius=Math.Min(r.right,r.bottom)/11;
        colors[angle/3]=GetPixel(dc,r.right/2+(int)(radius*Math.Cos(rad)),r.bottom/2+(int)(radius*Math.Sin(rad)));
      }
    } finally { ReleaseDC(window,dc); }
    return colors;
  }
  public static int Difference(uint[] a,uint[] b) {
    int count=0;
    for (int i=0;i<a.Length;i++) if (a[i]!=b[i]) count++;
    return count;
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
    $exe = Join-Path $repo "$configuration/TreePie.exe"
    if ([WatchSmoke]::Watched($fixture)) { throw 'Fixture already in use' }
    $writer = if ($busy) { [WatchSmoke]::Churn((Join-Path $fixture 'module-1')) }
    $app = $null
    try {
        $app = Start-Process -FilePath $exe -ArgumentList '--watch', ('"' + $fixture + '"') -PassThru
        $wait = [Diagnostics.Stopwatch]::StartNew()
        do {
            Start-Sleep -Milliseconds 50
            $app.Refresh()
            if ($app.HasExited -or $wait.ElapsedMilliseconds -gt 15000) {
                throw "No watcher after startup in $configuration"
            }
        } until ([WatchSmoke]::IsChartWindow($app.MainWindowHandle) -and [WatchSmoke]::Watched($fixture))
        $window = $app.MainWindowHandle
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
    $before = [WatchSmoke]::SampleChart($window)
    $payload = Join-Path $fixture 'module-1/large.bin'
    [IO.File]::WriteAllBytes($payload, [byte[]]::new(1048576))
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
    [IO.File]::WriteAllBytes((Join-Path $child.FullName 'input.dat'), [byte[]]::new($bytes))
}
foreach ($configuration in 'Release','Debug') {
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
