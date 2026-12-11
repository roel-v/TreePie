# Builds an MSI and a portable ZIP. Use -OutputDirectory to archive both.
[CmdletBinding()]
param([string]$OutputDirectory,
      [ValidateSet('local','auto','snapshot','nightly','milestone','release')]
      [string]$BuildClass = 'local')

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$work = Join-Path $root 'x64\packaging'
$toolCache = Join-Path $work 'tools'
. "$PSScriptRoot\package-version.ps1"
function Read-Git([string[]]$Arguments) {
    $value = & git -C $root @Arguments
    if ($LASTEXITCODE) { throw "git $Arguments failed." }
    $value
}
$commit = Read-Git @('rev-parse','HEAD')
if ((Read-Git @('rev-parse','--is-shallow-repository')) -eq 'true') {
    throw 'Packaging needs full Git history for the build number. Fetch the full history first.'
}
$branch = Read-Git @('branch','--show-current')
$count = Read-Git @('rev-list','--count',$commit)
$clean = !(Read-Git @('status','--porcelain','--untracked-files=normal'))
$version = Get-TreePiePackageVersion ([xml](Get-Content "$root\version.xml" -Raw)) $BuildClass $count $branch $commit $clean
$packageBase = "TreePie-$($version.Label)-x64"

function Get-WixTool($package, $hash, $relativeFile) {
    $folder = Join-Path $toolCache "$package-5.0.2"
    $archive = "$folder.nupkg"
    if (!(Test-Path -LiteralPath $archive)) {
        $download = "$archive.$([guid]::NewGuid()).download"
        try {
            Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/$package/5.0.2/$package.5.0.2.nupkg" -OutFile $download -UseBasicParsing
            if ((Get-FileHash $download).Hash -ne $hash) { throw "Invalid download hash for $package" }
            Move-Item -LiteralPath $download -Destination $archive
        } finally {
            if (Test-Path -LiteralPath $download) { Remove-Item -LiteralPath $download }
        }
    }
    if ((Get-FileHash $archive).Hash -ne $hash) { throw "Invalid cached archive $archive" }
    # Extract the verified payload on every run, including after interrupted builds.
    New-Item -ItemType Directory -Force $folder | Out-Null
    & tar.exe -xf $archive -C $folder
    if ($LASTEXITCODE) { throw "Could not extract $archive" }
    Join-Path $folder $relativeFile
}

function New-WizardArtwork {
    Add-Type -AssemblyName System.Drawing
    $icon = [Drawing.Icon]::new("$root\assets\brand\treepie.ico", 128, 128)
    try {
        foreach ($kind in 'welcome','banner') {
            $width, $height = if ($kind -eq 'welcome') { 493, 312 } else { 493, 58 }
            $bitmap = [Drawing.Bitmap]::new($width, $height)
            $graphics = [Drawing.Graphics]::FromImage($bitmap)
            try {
                $graphics.Clear([Drawing.Color]::White)
                if ($kind -eq 'welcome') {
                    $brush = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#004B49'))
                    try { $graphics.FillRectangle($brush, 0, 0, 160, $height) } finally { $brush.Dispose() }
                    $box = [Drawing.Rectangle]::new(28, 99, 104, 104)
                } else {
                    $box = [Drawing.Rectangle]::new(438, 6, 46, 46)
                }
                $graphics.DrawIcon($icon, $box)
                $bitmap.Save("$work\$kind.bmp", [Drawing.Imaging.ImageFormat]::Bmp)
            } finally { $graphics.Dispose(); $bitmap.Dispose() }
        }
    } finally { $icon.Dispose() }
}

if (!(Test-Path -LiteralPath "$env:VCPKG_ROOT\vcpkg.exe")) { throw 'Set VCPKG_ROOT to a bootstrapped vcpkg checkout.' }
$msbuild = (Get-Command MSBuild.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (!$msbuild) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $msbuild = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\Current\Bin\amd64\MSBuild.exe' | Select-Object -First 1
}
if (!$msbuild) { throw 'Install Visual Studio with the C++ desktop workload.' }

$buildEnv = @{
    TEMP = "$work\temp"; TMP = "$work\temp"
    VCPKG_DOWNLOADS = "$env:VCPKG_ROOT\downloads"
    VCPKG_DEFAULT_BINARY_CACHE = "$env:VCPKG_ROOT\archives"
}
$saved = @{}
$buildLock = $null
try {
    foreach ($key in @($buildEnv.Keys)) {
        $saved[$key] = [Environment]::GetEnvironmentVariable($key)
        if ($key -like 'VCPKG_*' -and $saved[$key]) { $buildEnv[$key] = $saved[$key] }
        New-Item -ItemType Directory -Force $buildEnv[$key] | Out-Null
        [Environment]::SetEnvironmentVariable($key, $buildEnv[$key])
    }
    New-Item -ItemType Directory -Force $toolCache | Out-Null
    $buildLock = [IO.File]::Open("$work\package.lock", 'OpenOrCreate', 'ReadWrite', 'None')
    $wix = Get-WixTool 'wix' 'F30EF0C74E2A986126539C5780BE93AC24E8136EAF723B1937B26272703AE173' 'tools\net6.0\any\wix.dll'
    $ui = Get-WixTool 'wixtoolset.ui.wixext' '5EF2C707614B9F70B6BBADD2D4ABCB4124EFEE215E9B16BFBC80113079A604C7' 'wixext5\WixToolset.UI.wixext.dll'
    $buildTarget = if ($BuildClass -eq 'local') { '/t:Build' } else { '/t:Rebuild' }
    & $msbuild "$root\TreePie.sln" $buildTarget /m /nologo /v:minimal /p:Configuration=Release /p:Platform=x64 "/p:TreePieVersionLabel=$($version.Label)"
    if ($LASTEXITCODE) { throw 'Release build failed.' }
    if ((Get-Item "$root\Release\TreePie.exe").VersionInfo.ProductVersion -cne $version.Label) {
        throw 'Release executable does not carry the expected package version.'
    }

    $share = "$root\vcpkg_installed\x64-windows-static\x64-windows-static\share"
    $notices = foreach ($port in 'boost-program-options','imgui','sqlite3') {
        $port
        Get-Content -LiteralPath "$share\$port\copyright" -Raw -Encoding UTF8
    }
    $notices | Set-Content -LiteralPath "$work\Third-party notices.txt" -Encoding UTF8
    New-WizardArtwork
    $defines = @('-d',"Root=$root",'-d',"Work=$work",'-d',"Version=$($version.MsiVersion)",
        '-d',"Label=$($version.Label)")
    $msi = "$work\obj\$packageBase.msi"
    & dotnet --roll-forward Major $wix build "$root\installer\TreePie.wxs" -arch x64 -ext $ui -culture en-US @defines -intermediateFolder "$work\obj" -o $msi
    if ($LASTEXITCODE) { throw 'WiX build failed.' }
    $zip = "$work\obj\$packageBase.zip"
    Compress-Archive -LiteralPath "$root\Release\TreePie.exe","$work\Third-party notices.txt","$root\installer\TreePie.portable" -DestinationPath $zip -Force
    if ($BuildClass -ne 'local' -and ((Read-Git @('rev-parse','HEAD')) -ne $commit -or
        (Read-Git @('status','--porcelain','--untracked-files=normal')))) {
        throw 'Git source changed while building the official package.'
    }
    $destination = $work
    if ($OutputDirectory) {
        $destination = (New-Item -ItemType Directory -Path $OutputDirectory -Force).FullName
    }
    foreach ($candidate in $msi,$zip) {
        $filename = Split-Path $candidate -Leaf
        $artifact = Join-Path $work $filename
        Move-Item -LiteralPath $candidate -Destination $artifact -Force
        $target = Join-Path $destination $filename
        if ($target -ne $artifact) { Copy-Item -LiteralPath $artifact -Destination $target }
        Get-Item -LiteralPath $target
    }
} finally {
    if ($buildLock) { $buildLock.Dispose() }
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, $saved[$key]) }
}
