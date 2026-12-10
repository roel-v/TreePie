# Run against the Release executable built with tools/cache-test-output.targets.
param(
    [string]$Root = 'D:\',
    [string]$Session = [guid]::NewGuid().ToString('N'),
    [switch]$Build,
    [switch]$RequireHit,
    [switch]$WaitForCatchUp
)
$ErrorActionPreference = 'Stop'
if ($Session -cnotmatch '^[0-9a-f]{32}$') { throw 'Expected a 32-digit test session identifier' }
$Root=[IO.Path]::GetFullPath($Root)
$repo = Split-Path $PSScriptRoot
$protectedSession = $env:TREEPIE_TEST_SESSION
$originalTemp = $env:TEMP
$originalTmp = $env:TMP
$exe = Join-Path $repo 'x64/CacheTest/TreePieCacheTest.exe'
$env:TREEPIE_TEST_SESSION = $Session
$env:TEMP = $env:TMP = Join-Path $repo 'x64/RecoveryTemp'
. (Join-Path $PSScriptRoot 'cache-window-probe.ps1')
$buildProcess=$null
$app=$null
try {
    if($Build) {
        $msbuild = 'C:/Program Files/Microsoft Visual Studio/18/Community/MSBuild/Current/Bin/amd64/MSBuild.exe'
        $out = Join-Path $repo 'x64/CacheLoad'
        [IO.Directory]::CreateDirectory($out) | Out-Null
        $buildProcess=Start-Process $msbuild -WorkingDirectory $repo -WindowStyle Hidden -PassThru -ArgumentList @(
            'TreePie.sln','/t:Rebuild','/p:Configuration=Release','/p:Platform=x64',
            "/p:OutDir=$out/","/p:IntDir=$out/",'/p:VcpkgManifestInstall=false','/nologo','/v:minimal',
            "/p:ForceImportBeforeCppTargets=$repo/tools/cache-test-output.targets"
        ) -RedirectStandardOutput (Join-Path $out 'build.log')
    }
    $start=[CacheProbe]::GetTickCount64()
    $argument = if ($Root -match '^[A-Za-z]:\\$') { $Root } else { '"' + $Root.TrimEnd('\') + '"' }
    $app=Start-Process $exe -ArgumentList '--watch', $argument -PassThru
    $identity=[Security.Principal.WindowsIdentity]::GetCurrent()
    $admin=[Security.Principal.WindowsPrincipal]::new($identity).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    $suffix=if($admin){'-admin'}else{''}
    $db="D:/TreePieCache-$($identity.User.Value)$suffix-test-$Session/snapshots-v1.sqlite"
    $peak=0L
    $saveStart=0L
    $saveDuration=0L
    $positioned=$false
    $interactive=0
    $verified=0
    $second=0
    $worst=0
    do {
        $app.Refresh()
        if($app.HasExited){throw "TreePie exited with $($app.ExitCode)"}
        $w=$app.MainWindowHandle
        if($w -and !$positioned -and $app.MainWindowTitle.StartsWith('TreePie')) {
            $positioned=[CacheProbe]::SetWindowPos($w,[IntPtr]::Zero,-12000,0,0,0,21)
        }
        if($w -and $app.MainWindowTitle.StartsWith(('TreePie   |   '+$Root),[StringComparison]::OrdinalIgnoreCase) -and
           ([CacheProbe]::GetProp($w,'TreePie.Cached').ToInt64() -or [CacheProbe]::GetProp($w,'TreePie.Verified').ToInt64())) {
            if(!$interactive) {
                $rect=New-Object CacheProbe+Rect
                [void][CacheProbe]::GetClientRect($w,[ref]$rect)
                $scale=[Math]::Min([Math]::Min($rect.right,$rect.bottom)/6,($rect.bottom/2-52)/2.45)
                $x=[int]($rect.right/2+.24*$scale); $y=[int]($rect.bottom/2-.94*$scale)
                $pos=($y -shl 16) -bor $x
                $title=$app.MainWindowTitle
                [CacheProbe]::Send($w,512,$pos)
                [CacheProbe]::Send($w,515,$pos)
                $app.Refresh()
                if(!$app.MainWindowTitle.StartsWith('TreePie   |') -or $app.MainWindowTitle.Length -le $title.Length){
                    throw 'Hover and double-click did not zoom into a child'
                }
                $interactive=[CacheProbe]::GetTickCount64()-$start
                Write-Host "Chart accepted hover and zoom at ${interactive} ms"
                [CacheProbe]::Send($w,514,((12 -shl 16) -bor 15))
            }
            $probe=[CacheProbe]::GetTickCount64()
            [CacheProbe]::Send($w,0,0)
            $worst=[Math]::Max($worst,[CacheProbe]::GetTickCount64()-$probe)
            $cached=[CacheProbe]::GetProp($w,'TreePie.Cached').ToInt64()
            $live=[CacheProbe]::GetProp($w,'TreePie.Verified').ToInt64()
            if($live -and !$verified){$verified=$live-$start}
            $lastLive=[CacheProbe]::GetProp($w,'TreePie.LastLive').ToInt64()
            if($verified -and $lastLive-$start -gt $verified+100){$second=$lastLive-$start}
        }
        if ($verified -and (Test-Path -LiteralPath $db)) {
            $files=@(Get-Item -LiteralPath $db)
            $journal=Get-Item -LiteralPath ($db+'-journal') -ErrorAction SilentlyContinue
            if ($journal) {
                $files+=$journal
                if (!$saveStart){$saveStart=[CacheProbe]::GetTickCount64()}
            } elseif ($saveStart -and !$saveDuration) {
                $saveDuration=[CacheProbe]::GetTickCount64()-$saveStart
            }
            $peak=[Math]::Max($peak,[long](($files | Measure-Object Length -Sum).Sum))
        }
        if([CacheProbe]::GetTickCount64()-$start -gt 900000){throw 'Timed out waiting for verification'}
        Start-Sleep -Milliseconds 80
    } until ($interactive -and $verified -and (!$Build -or $buildProcess.HasExited) -and (!$WaitForCatchUp -or $second))
    if($Build -and $buildProcess.ExitCode -ne 0){throw "Build failed: $($buildProcess.ExitCode)"}
    if($RequireHit -and (!$cached -or $interactive -ge $verified)){throw 'Cached interaction did not precede verification'}
    [pscustomobject]@{Session=$Session;Root=$Root;Hit=[bool]$cached;Build=[bool]$Build;InteractiveMs=$interactive;
        VerifiedMs=$verified;SubsequentVerificationMs=$second;WorstHeartbeatMs=$worst;
        ObservedPeakBytes=$peak;FirstObservedTransactionMs=$saveDuration} | ConvertTo-Json -Compress
} finally {
    if($app -and !$app.HasExited){[void]$app.CloseMainWindow();if(!$app.WaitForExit(120000)){throw 'TreePie close timed out'}}
    if($buildProcess -and !$buildProcess.HasExited){$buildProcess.WaitForExit()}
    $env:TREEPIE_TEST_SESSION=$protectedSession
    $env:TEMP=$originalTemp
    $env:TMP=$originalTmp
}
