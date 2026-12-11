# Run in an x64 Visual Studio developer shell after installing the manifest triplet.
$ErrorActionPreference='Stop'
$repo=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$output=Join-Path $repo 'x64/SnapshotTests'
[IO.Directory]::CreateDirectory($output) | Out-Null
$triplet=Join-Path $repo 'vcpkg_installed/x64-windows-static/x64-windows-static'
$oldTemp=$env:TEMP
$oldTmp=$env:TMP
Push-Location $output
try {
    $env:TEMP=$env:TMP=$output
    $common=@('/nologo','/std:c++latest','/EHsc','/MT','/UNDEBUG',"$repo/DirectoryNode.cpp")
    & cl @common "$repo/tools/test-tree-publication.cpp" "$repo/DirectoryModel.cpp" "$repo/PathUtils.cpp" /Fe:publication-test.exe
    if($LASTEXITCODE){throw 'Publication test build failed'}
    & ./publication-test.exe
    if($LASTEXITCODE){throw 'Tree publication test failed'}
    & cl @common "$repo/tools/test-radial-layout.cpp" "$repo/RadialLayout.cpp" /Fe:layout-test.exe
    if($LASTEXITCODE){throw 'Layout test build failed'}
    & ./layout-test.exe
    if($LASTEXITCODE){throw 'Independent layout test failed'}
    & cl @common "$repo/tools/test-refresh-order.cpp" "$repo/RefreshScheduler.cpp" "$repo/ScanCoordinator.cpp" "$repo/DirectoryModel.cpp" "$repo/PathUtils.cpp" user32.lib /Fe:refresh-test.exe
    if($LASTEXITCODE){throw 'Refresh ordering test build failed'}
    & ./refresh-test.exe
    if($LASTEXITCODE){throw 'Refresh ordering test failed'}
    & cl @common "$repo/tools/test-scan-outcome.cpp" "$repo/DirectoryScanner.cpp" "$repo/CacheIdentity.cpp" advapi32.lib shell32.lib /Fe:scan-test.exe
    if($LASTEXITCODE){throw 'Scanner test build failed'}
    & ./scan-test.exe (Join-Path $output ([guid]::NewGuid().ToString('N')))
    if($LASTEXITCODE){throw 'Scanner outcome test failed'}
    & cl @common "$repo/tools/test-snapshot-store.cpp" "$repo/SnapshotStore.cpp" "$repo/SnapshotWriter.cpp" "$repo/Utf8.cpp" "/I$triplet/include" "$triplet/lib/sqlite3.lib" /Fe:store-test.exe
    if($LASTEXITCODE){throw 'Store test build failed'}
    & ./store-test.exe (Join-Path $output ([guid]::NewGuid().ToString('N')))
    if($LASTEXITCODE){throw 'Snapshot store test failed'}
    'Scanner outcomes and SQLite persistence tests passed.'
} finally {
    Pop-Location
    $env:TEMP=$oldTemp
    $env:TMP=$oldTmp
}
