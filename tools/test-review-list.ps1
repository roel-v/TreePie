# Run in an interactive PowerShell desktop with an empty or text-only clipboard.
param([string]$exe = (Join-Path $PSScriptRoot '../Release/TreePie.exe'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms,System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Drawing;
public class ReviewTest {
  [DllImport("user32")] public static extern IntPtr SendMessage(IntPtr w,uint m,IntPtr wp,IntPtr lp);
  [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr w);
  [DllImport("user32")] public static extern bool ClientToScreen(IntPtr w,ref Point p);
  [StructLayout(LayoutKind.Sequential)] public struct Rect {public int left,top,right,bottom;}
  [DllImport("user32")] public static extern bool GetClientRect(IntPtr w,out Rect r);
  [DllImport("user32")] public static extern uint GetDoubleClickTime();
  [DllImport("user32")] public static extern uint GetClipboardSequenceNumber();
  [DllImport("user32")] public static extern IntPtr GetDC(IntPtr w);
  [DllImport("user32")] public static extern int ReleaseDC(IntPtr w,IntPtr dc);
  [DllImport("gdi32")] public static extern uint GetPixel(IntPtr dc,int x,int y);
}
'@ -ReferencedAssemblies System.Drawing.Primitives
$testRoot=(Resolve-Path (Join-Path $PSScriptRoot '../Debug')).Path
$root=Join-Path $testRoot ('review-ui-'+[guid]::NewGuid().ToString('N'))
$saved=[Windows.Forms.Clipboard]::GetDataObject()
if($saved -and @($saved.GetFormats($false)|Where-Object {$_ -notin 'Text','UnicodeText','Locale','OEMText','System.String'}).Count){throw 'Clipboard contains non-text data; run with a text-only clipboard'}
$savedText=[Windows.Forms.Clipboard]::GetText()
$cursor=[Windows.Forms.Cursor]::Position
$ownedClipboard=$null
try {
foreach($i in 0..9) {
    $leaf=[IO.Directory]::CreateDirectory((Join-Path $root "Project-$i/子-é"))
    [IO.File]::WriteAllBytes((Join-Path $leaf.FullName 'file'),[byte[]]::new(100-$i))
}
$app=Start-Process $exe -ArgumentList ('"'+$root+'"') -PassThru
$limit=[Diagnostics.Stopwatch]::StartNew()
do {Start-Sleep -Milliseconds 100;$app.Refresh();if($app.HasExited -or $limit.Elapsed.TotalSeconds -gt 12){throw 'Chart startup failed'}} until($app.MainWindowTitle -like 'TreePie * | *')
$window=$app.MainWindowHandle
[void][ReviewTest]::SetForegroundWindow($window)
$rect=New-Object ReviewTest+Rect
[void][ReviewTest]::GetClientRect($window,[ref]$rect)
$w=$rect.right;$h=$rect.bottom
$origin=[Drawing.Point]::new(0,0)
[void][ReviewTest]::ClientToScreen($window,[ref]$origin)
$scale=[Math]::Min([Math]::Min($w,$h)/6.0,($h/2-52)/2.45)
function mouse([int]$x,[int]$y,[uint32]$message=512){
    [Windows.Forms.Cursor]::Position=[Drawing.Point]::new($origin.X+$x,$origin.Y+$y)
    [void][ReviewTest]::SendMessage($window,$message,[IntPtr]::Zero,[IntPtr](($y -shl 16) -bor $x))
}
function click([int]$x,[int]$y){
    mouse $x $y
    Start-Sleep -Milliseconds 100
    mouse $x $y 513
    Start-Sleep -Milliseconds 40
    mouse $x $y 514
}
function settle {Start-Sleep -Milliseconds ([ReviewTest]::GetDoubleClickTime()+120)}
function segment($angle,$radius){
    $r=$angle*[Math]::PI/180
    @([int]($w/2+$scale*$radius*[Math]::Sin($r)),[int]($h/2-$scale*$radius*[Math]::Cos($r)))
}
function toggle($angle,$radius){$p=segment $angle $radius; click $p[0] $p[1];settle}
function panelTop($count){$h-54-52-20*[Math]::Min($count,3)}
function removeRow([int]$x,[int]$y){
    mouse $x $y
    mouse $x $y 516
    mouse $x $y 517
    Start-Sleep -Milliseconds 100
    click ($x+22) ($y+12)
    Start-Sleep -Milliseconds 100
}
function expectCopy($count,$expected){
    $sequence=[ReviewTest]::GetClipboardSequenceNumber()
    click ($w-85) ((panelTop $count)+18)
    $wait=[Diagnostics.Stopwatch]::StartNew()
    while([ReviewTest]::GetClipboardSequenceNumber() -eq $sequence){
        if($wait.Elapsed.TotalSeconds -gt 2){throw "The copy click for $count rows did not update the clipboard"}
        Start-Sleep -Milliseconds 50
    }
    $actual=[Windows.Forms.Clipboard]::GetText()
    if($actual.StartsWith($root)){$script:ownedClipboard=$actual}
    if($actual -cne $expected){if($actual.StartsWith($root)){Write-Host $actual.Replace($root,'<fixture>')};throw "Unexpected clipboard for $count rows (text length $($actual.Length))"}
}
function pixel($p){
    $dc=[ReviewTest]::GetDC($window)
    try {[ReviewTest]::GetPixel($dc,$p[0],$p[1])} finally {[void][ReviewTest]::ReleaseDC($window,$dc)}
}
$project=Join-Path $root Project-0
$except=Join-Path $project '子-é'
toggle 18 1.18
$panelWidth=[Math]::Min([Math]::Clamp([int][Math]::Floor($w/4),180,288),[int][Math]::Floor($w/2)-20)
$dx=[Math]::Max(0,$w/2-8-$panelWidth)
$dy=[Math]::Max(0,(panelTop 3)-$h/2)
$scale=[Math]::Min($scale,([Math]::Sqrt($dx*$dx+$dy*$dy)-12)/2.45)
expectCopy 1 $project
toggle 18 2.0
expectCopy 2 "$project except $except"
mouse ($w-175) ((panelTop 2)+60)
Start-Sleep -Milliseconds 180
$sample=segment 17 2.05
if((pixel $sample) -ne 0x6622ae){throw 'Hovering the exclusion did not highlight its chart sector'}
removeRow ($w-175) ((panelTop 2)+60)
expectCopy 1 $project
$angle=360*100/955
$lines=@($project)
foreach($i in 1..8){
    $sweep=360*(100-$i)/955
    toggle ($angle+$sweep/2) 1.18
    $angle+=$sweep
    $lines+=Join-Path $root "Project-$i"
}
expectCopy 9 ($lines -join "`r`n")
$x=$w-150;$y=(panelTop 9)+80
mouse $x $y
$screenPos=(($origin.Y+$y) -shl 16) -bor ($origin.X+$x)
foreach($i in 1..6){[void][ReviewTest]::SendMessage($window,522,[IntPtr](-120 -shl 16),[IntPtr]$screenPos);Start-Sleep -Milliseconds 45}
$p=segment 313 1.18
mouse ($w-150) ($h-70)
Start-Sleep -Milliseconds 120
if((pixel $p) -ne 0x6622ae){
    $angles=@(foreach($a in 0..35){if((pixel (segment ($a*10+2) 1.18)) -eq 0x6622ae){$a*10+2}})
    throw "Scrolling did not preview the last row. Highlighted angles: $angles"
}
removeRow ($w-150) ($h-70)
expectCopy 8 ($lines[0..7] -join "`r`n")
toggle 313 1.18
expectCopy 9 ($lines -join "`r`n")
toggle 18 1.18
expectCopy 8 ($lines[1..8] -join "`r`n")
$p=segment 18 1.18
click $p[0] $p[1];mouse $p[0] $p[1] 515;mouse $p[0] $p[1] 514;settle
$app.Refresh()
if(!$app.MainWindowTitle.EndsWith($project)){throw 'Double-click failed to zoom'}
expectCopy 8 ($lines[1..8] -join "`r`n")
[void][ReviewTest]::SendMessage($window,256,[IntPtr]116,[IntPtr]::Zero)
Start-Sleep -Milliseconds 800
expectCopy 8 ($lines[1..8] -join "`r`n")
'Passed chart toggles, exclusion preview, Unicode clipboard, scrolling, zoom and rescan.'
} finally {
    if($app -and !$app.HasExited){[void]$app.CloseMainWindow();if(!$app.WaitForExit(3000)){$app.Kill();$app.WaitForExit()}}
    if($null -ne $ownedClipboard -and [Windows.Forms.Clipboard]::GetText() -ceq $ownedClipboard){
        if($savedText){[Windows.Forms.Clipboard]::SetText($savedText)}else{[Windows.Forms.Clipboard]::Clear()}
    }
    [Windows.Forms.Cursor]::Position=$cursor
    $path=(Resolve-Path $root).Path
    if((Split-Path $path) -eq $testRoot -and (Split-Path -Leaf $path) -match '^review-ui-[0-9a-f]{32}$'){Remove-Item -LiteralPath $path -Recurse -Force}
}
