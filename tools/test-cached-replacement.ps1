# Run the instrumented x64 Release build against a disposable deterministic tree.
param([string]$Exe=(Join-Path $PSScriptRoot '../x64/CacheTest/TreePieCacheTest.exe'))
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'cache-window-probe.ps1')
Add-Type @'
using System;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
public class CacheLock {
    [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]
    public static extern SafeFileHandle CreateFile(string path,uint access,uint share,IntPtr security,
                                                   uint mode,uint flags,IntPtr template);
}
'@
$testRoot=(Resolve-Path (Join-Path $PSScriptRoot '../Debug')).Path
$session=[guid]::NewGuid().ToString('N')
$root=Join-Path $testRoot "cache-fixture-$session"
$before=$env:TREEPIE_TEST_SESSION
$env:TREEPIE_TEST_SESSION=$session
$db=Join-Path (Split-Path $Exe) "Cache-test-$session/snapshots-v1.sqlite"
$app=$null
$gate=$null
$lock=$null
function launch($path, $watchOption='--no-watch') {
    $script:app=Start-Process $Exe -ArgumentList $watchOption, ('"'+$path+'"') -PassThru
}
function waitFor($condition,$description){
    $timer=[Diagnostics.Stopwatch]::StartNew()
    do {
        $app.Refresh()
        if ($app.HasExited -or $timer.Elapsed.TotalSeconds -gt 20){throw "Timed out: $description"}
        if (& $condition){return}
        Start-Sleep -Milliseconds 25
    } while($true)
}
function marker($key) {
    [CacheProbe]::GetProp($app.MainWindowHandle,"TreePie.$key").ToInt64()
}
function closeTest {
    if($app -and !$app.HasExited){
        [void]$app.CloseMainWindow()
        if(!$app.WaitForExit(15000)){throw 'Window did not close'}
    }
}
try {
    $a=[IO.Directory]::CreateDirectory((Join-Path $root 'Archive'))
    $b=[IO.Directory]::CreateDirectory((Join-Path $root 'Projects'))
    [IO.File]::WriteAllBytes((Join-Path $a.FullName 'test.bin'),[byte[]]::new(1000))
    [IO.File]::WriteAllBytes((Join-Path $b.FullName 'keep.bin'),[byte[]]::new(100))
    launch $root
    waitFor {marker Verified} 'seed scan'
    closeTest
    if(!(Test-Path -LiteralPath $db)){throw 'Seed snapshot missing'}
    node --no-warnings -e "new(require('node:sqlite').DatabaseSync)(process.argv[1]).exec('UPDATE captures SET at=946684800')" $db
    if($LASTEXITCODE){throw 'Could not date the test snapshot'}
    [IO.File]::Move((Join-Path $a.FullName 'test.bin'),(Join-Path $b.FullName 'moved.bin'))
    $gate=[Threading.EventWaitHandle]::new($false,[Threading.EventResetMode]::ManualReset,"Local\TreePie-Verify-$session")
    launch $root
    waitFor {(marker Cached) -and $app.MainWindowTitle.EndsWith($root)} 'old chart'
    $window=$app.MainWindowHandle
    $rect=New-Object CacheProbe+Rect
    [void][CacheProbe]::GetClientRect($window,[ref]$rect)
    $scale=[Math]::Min([Math]::Min($rect.right,$rect.bottom)/6,($rect.bottom/2-52)/2.45)
    $point=(([int]($rect.bottom/2-.94*$scale)) -shl 16) -bor ([int]($rect.right/2+.24*$scale))
    [CacheProbe]::Send($window,512,$point)
    [CacheProbe]::Send($window,515,$point)
    waitFor {$app.MainWindowTitle.EndsWith('\Archive')} 'cached zoom'
    [CacheProbe]::Key($window,116)
    if(marker Verified){throw 'Superseded verification published while the gate was closed'}
    [void]$gate.Set()
    waitFor {(marker Verified) -and $app.MainWindowTitle.EndsWith($root)} 'nearest surviving zoom ancestor'
    closeTest
    node --no-warnings -e "const d=new(require('node:sqlite').DatabaseSync)(process.argv[1]);const r=d.prepare('select name,b from nodes order by i').all();if(r.length!==2||r[0].b!==1100||r[1].name!=='Projects'||r[1].b!==1100)process.exit(1)" $db
    if($LASTEXITCODE){throw 'Same-byte move did not update the verified branches'}
    [void]$gate.Reset()
    launch $b.FullName
    waitFor {(marker Cached) -and $app.MainWindowTitle.EndsWith('\Projects')} 'cached child from parent snapshot'
    $lock=[CacheLock]::CreateFile($b.FullName,1,0,[IntPtr]::Zero,3,0x02000000,[IntPtr]::Zero)
    if($lock.IsInvalid){throw 'Could not lock the fixture'}
    [void]$gate.Set()
    waitFor {marker Failed} 'failed verification'
    if((marker Verified) -or !$app.MainWindowTitle.EndsWith('\Projects')){throw 'Failure replaced the cached chart'}
    $lock.Dispose()
    [CacheProbe]::Key($app.MainWindowHandle,116)
    waitFor {marker Verified} 'F5 retry after failure'
    closeTest
    [void]$gate.Reset()
    launch $root '--watch'
    waitFor {marker Cached} 'cached chart with verification in flight'
    [CacheProbe]::Key($app.MainWindowHandle,87)
    [void]$gate.Set()
    waitFor {marker Verified} 'paused watch allows verification to finish'
    $lock=[CacheLock]::CreateFile($root,1,0,[IntPtr]::Zero,3,0x02000000,[IntPtr]::Zero)
    if($lock.IsInvalid){throw 'Completing verification reopened the paused watcher'}
    $lock.Dispose()
    [void]$gate.Reset()
    [CacheProbe]::Key($app.MainWindowHandle,116)
    closeTest # The blocked worker must exit on cancellation without opening the gate.
    'Passed cache replacement, failed verification and retry, pause during verification, and close during F5.'
} finally {
    if($gate){[void]$gate.Set()}
    if($lock){$lock.Dispose()}
    closeTest
    if($gate){$gate.Dispose()}
    $env:TREEPIE_TEST_SESSION=$before
    $resolved=(Resolve-Path -LiteralPath $root).Path
    if((Split-Path $resolved) -eq $testRoot -and (Split-Path -Leaf $resolved) -eq "cache-fixture-$session"){
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
