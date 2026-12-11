# Run the instrumented build on a visible Windows desktop.
param([string]$Exe=(Join-Path $PSScriptRoot '../x64/CacheTest/TreePieCacheTest.exe'))
$ErrorActionPreference='Stop'
$testRoot=(Resolve-Path (Join-Path $PSScriptRoot '../Debug')).Path
$previousSession=$env:TREEPIE_TEST_SESSION
. (Join-Path $PSScriptRoot 'cache-window-probe.ps1')
Add-Type -AssemblyName System.Windows.Forms,System.Drawing
Add-Type @"
using System;
using System.Drawing;
using System.Runtime.InteropServices;
public class HoverProbe {
 [DllImport("user32")] public static extern bool ClientToScreen(IntPtr w,ref Point p);
 [DllImport("user32")] public static extern IntPtr GetDC(IntPtr w);
 [DllImport("user32")] public static extern int ReleaseDC(IntPtr w,IntPtr dc);
 [DllImport("gdi32")] public static extern uint GetPixel(IntPtr dc,int x,int y);
}
"@ -ReferencedAssemblies System.Drawing.Primitives
$env:TREEPIE_TEST_SESSION=[guid]::NewGuid().ToString('N')
$case=[IO.Directory]::CreateDirectory("$testRoot/nav-$env:TREEPIE_TEST_SESSION").FullName
$root=[IO.Directory]::CreateDirectory("$case/tree").FullName
$bin=[IO.Directory]::CreateDirectory("$case/app").FullName
Copy-Item -LiteralPath $Exe -Destination "$bin/TreePie.exe"
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../installer/TreePie.portable') -Destination $bin
$c=[IO.Directory]::CreateDirectory("$root/A/B/C").FullName
$z=[IO.Directory]::CreateDirectory("$root/Z").FullName
[IO.File]::WriteAllBytes("$c/payload",[byte[]]::new(9000))
[IO.File]::WriteAllBytes("$root/A/B/keep",[byte[]]::new(100))
[IO.File]::WriteAllBytes("$z/payload",[byte[]]::new(3000))
$oldCursor=[Windows.Forms.Cursor]::Position
function waitFor($condition,$name){
 $start=[Diagnostics.Stopwatch]::StartNew()
 do { Start-Sleep -Milliseconds 50; $app.Refresh();if($app.HasExited -or $start.Elapsed.TotalSeconds -gt 40){throw "Timeout: $name"} }until((& $condition))
}
function msg($point,$message){
 [CacheProbe]::Send($w,$message,(($point.Y -shl 16) -bor $point.X))
}
function polar($angle,$radius) {
 $a=$angle*[Math]::PI/180
 [Drawing.Point]::new([int]($r.right/2+$scale*$radius*[Math]::Sin($a)),[int]($r.bottom/2-$scale*$radius*[Math]::Cos($a)))
}
function pixel($point){
 $dc=[HoverProbe]::GetDC($w)
 try{[HoverProbe]::GetPixel($dc,$point.X,$point.Y)}finally{[void][HoverProbe]::ReleaseDC($w,$dc)}
}
function aim($point) {
 [Windows.Forms.Cursor]::Position=[Drawing.Point]::new($origin.X+$point.X,$origin.Y+$point.Y)
 msg $point 512
}
function zoom($point,$path) {
 aim $point;msg $point 515
 waitFor {$app.MainWindowTitle.EndsWith($path)} "zoom to $path"
}
$app=Start-Process "$bin/TreePie.exe" -ArgumentList ('"'+$root+'"') -PassThru
try {
 waitFor {$app.MainWindowHandle -and [CacheProbe]::GetProp($app.MainWindowHandle,'TreePie.Verified').ToInt64()} 'live root'
 $w=$app.MainWindowHandle
 [void][CacheProbe]::SetWindowPos($w,[IntPtr](-1),48,48,1056,788,16)
 $r=New-Object CacheProbe+Rect
 [void][CacheProbe]::GetClientRect($w,[ref]$r)
 $scale=[Math]::Min([Math]::Min($r.right,$r.bottom)/6,($r.bottom/2-52)/2.45)
 $origin=[Drawing.Point]::Empty
 [void][HoverProbe]::ClientToScreen($w,[ref]$origin)
 $p=polar 60 1.03
 aim $p
 waitFor {(pixel $p) -eq 0x6622ae} 'initial hover'
 $last=[CacheProbe]::GetProp($w,'TreePie.LastLive')
 [IO.File]::WriteAllBytes("$z/payload",[byte[]]::new(40000))
 waitFor {[CacheProbe]::GetProp($w,'TreePie.LastLive') -ne $last} 'partial repair and sort'
 waitFor {(pixel $p) -eq 0x6622ae -and (pixel (polar 345 1.03)) -ne 0x6622ae} 'stationary hover moved from A to Z'
 zoom (polar 345 1.03) "$root\A"
 zoom (polar 10 1.03) "$root\A\B"
 zoom (polar 10 1.03) "$root\A\B\C"
 $last=[CacheProbe]::GetProp($w,'TreePie.LastLive')
 [IO.File]::WriteAllBytes("$root/A/trigger",[byte[]]::new(1000))
 waitFor {[CacheProbe]::GetProp($w,'TreePie.LastLive') -ne $last} 'ancestor repair'
 if(!$app.MainWindowTitle.EndsWith("$root\A\B\C")){throw 'Ancestor repair changed viewed folder'}
 [IO.File]::Delete("$c/payload")
 [IO.Directory]::Delete($c)
 waitFor {$app.MainWindowTitle.EndsWith("$root\A\B")} 'nearest surviving parent after deletion'
 $parent=[Drawing.Point]::new(20,12)
 aim $parent;msg $parent 513;msg $parent 514
 waitFor {$app.MainWindowTitle.EndsWith("$root\A")} 'Parent button'
 zoom (polar 0 0) $root
 aim $p;msg $p 513;msg $p 514
 Start-Sleep -Milliseconds ([Windows.Forms.SystemInformation]::DoubleClickTime+200)
 $row=[Drawing.Point]::new($r.right-155,$r.bottom-78)
 aim $row
 waitFor {(pixel $p) -eq 0x6622ae} 'review row highlights Z'
 $rowColor=pixel $row
 [IO.File]::Delete("$z/payload")
 [IO.Directory]::Delete($z)
 waitFor {(pixel $p) -ne 0x6622ae} 'deleted review path clears chart highlight'
 if((pixel $row) -ne $rowColor){throw 'Hovered review row disappeared after deletion'}
 'Passed stationary chart and review hover, ancestor repair, deletion fallback, Parent and hub navigation.'
}finally{
 if(!$app.HasExited){[void]$app.CloseMainWindow();if(!$app.WaitForExit(20000)){throw 'Close timeout'}}
 [Windows.Forms.Cursor]::Position=$oldCursor
 $owned=(Resolve-Path $case).Path
 if((Split-Path $owned) -eq $testRoot -and (Split-Path -Leaf $owned) -eq "nav-$env:TREEPIE_TEST_SESSION"){
    Remove-Item -LiteralPath $owned -Recurse -Force
 }
 $env:TREEPIE_TEST_SESSION=$previousSession
}
