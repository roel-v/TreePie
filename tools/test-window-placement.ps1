# Exercise the shipped portable application against the current Windows desktop.
param([Parameter(Mandatory)][string]$Zip)
$ErrorActionPreference = 'Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class PlacementProbe {
    [StructLayout(LayoutKind.Sequential)] public struct Point {public int x,y;}
    [StructLayout(LayoutKind.Sequential)] public struct Rect {public int left,top,right,bottom;}
    [StructLayout(LayoutKind.Sequential)] public struct Placement {
        public int length,flags,show; public Point min,max; public Rect normal;
    }
    [StructLayout(LayoutKind.Sequential)] public struct Monitor {
        public int size; public Rect bounds,work; public int flags;
    }
    [DllImport("user32")] public static extern bool GetWindowPlacement(IntPtr w,ref Placement placement);
    [DllImport("user32")] public static extern IntPtr MonitorFromWindow(IntPtr w,int fallback);
    [DllImport("user32")] public static extern bool GetMonitorInfo(IntPtr monitor,ref Monitor info);
    [DllImport("user32")] public static extern bool ShowWindow(IntPtr w,int cmd);
    [DllImport("user32")] public static extern bool SetWindowPos(IntPtr w,IntPtr after,int x,int y,int cx,int cy,int flags);
}
'@
$dir = Join-Path (Split-Path $PSScriptRoot) ("x64/placement-test-" + [guid]::NewGuid().ToString('N'))
Expand-Archive -LiteralPath $Zip -DestinationPath $dir
$fixture = New-Item -ItemType Directory -Path "$dir/scan"
Set-Content "$fixture/payload.txt" 'fixture'
$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
$data = if ($admin) { "$dir/Cache-admin" } else { $dir }
function Open-TestWindow {
    $script:app = Start-Process "$dir/TreePie.exe" -ArgumentList ('"' + $fixture.FullName + '"') -PassThru
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        Start-Sleep -Milliseconds 100
        $app.Refresh()
        if ($app.HasExited -or $timer.Elapsed.TotalSeconds -gt 20) { throw 'TreePie window failed to open.' }
    } until ($app.MainWindowHandle -ne 0 -and (Test-Path "$data/snapshots-v1.sqlite"))
    $app.MainWindowHandle
}
function Close-TestWindow {
    if (!$app.CloseMainWindow() -or !$app.WaitForExit(10000)) { throw 'TreePie failed to close.' }
}
function Read-Placement($window) {
    $p = [PlacementProbe+Placement]::new()
    $p.length = [Runtime.InteropServices.Marshal]::SizeOf($p)
    if (![PlacementProbe]::GetWindowPlacement($window,[ref]$p)) { throw 'Cannot read window placement.' }
    $p
}
try {
    $w = Open-TestWindow
    [void][PlacementProbe]::SetWindowPos($w,[IntPtr]::Zero,120,110,640,480,4)
    $before = (Read-Placement $w).normal
    Close-TestWindow
    $w = Open-TestWindow
    if (!$before.Equals((Read-Placement $w).normal)) { throw 'Normal placement did not round-trip.' }
    [void][PlacementProbe]::ShowWindow($w,3)
    Close-TestWindow
    $w = Open-TestWindow
    if ((Read-Placement $w).show -ne 3) { throw 'Maximized state did not round-trip.' }
    Close-TestWindow

    Set-Content "$data/window.ini" "[Window]`r`nPlacement=100000 100000 100640 100480 1 0" -Encoding ASCII
    $w = Open-TestWindow
    $p = Read-Placement $w
    $monitor = [PlacementProbe+Monitor]::new()
    $monitor.size = [Runtime.InteropServices.Marshal]::SizeOf($monitor)
    $handle = [PlacementProbe]::MonitorFromWindow($w,0)
    if (!$handle.ToInt64() -or ![PlacementProbe]::GetMonitorInfo($handle,[ref]$monitor)) { throw 'Window is off-screen.' }
    $width = $monitor.work.right - $monitor.work.left
    $height = $monitor.work.bottom - $monitor.work.top
    $wantWidth = [Math]::Min(640,$width)
    $wantHeight = [Math]::Min(480,$height)
    $r = $p.normal
    if ($p.show -ne 1 -or $r.right-$r.left -ne $wantWidth -or $r.bottom-$r.top -ne $wantHeight -or
        $r.left -ne ($monitor.bounds.left + [Math]::Floor(($width-$wantWidth)/2)) -or
        $r.top -ne ($monitor.bounds.top + [Math]::Floor(($height-$wantHeight)/2))) {
        throw "Unexpected fallback rectangle ($($r.left), $($r.top), $($r.right), $($r.bottom))."
    }
    Close-TestWindow
    "Passed portable cache, normal and maximized relaunch, and missing-monitor recovery at ($($r.left), $($r.top)), $wantWidth x $wantHeight."
} finally {
    if ($app -and !$app.HasExited) { $app.Kill(); $app.WaitForExit() }
}
