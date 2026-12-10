param(
    [string]$BaselineSourceRoot = "C:\tmp\treepie-baseline",
    [string]$CurrentSourceRoot = (Resolve-Path "$PSScriptRoot\..\..").Path,
    [string]$OutputPrefix = "scanner-benchmark-extended",
    [int]$Runs = 5,
    [string]$MsBuild = "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe"
)

$ErrorActionPreference = "Stop"
$Invariant = [Globalization.CultureInfo]::InvariantCulture
$RepoRoot = (Resolve-Path "$PSScriptRoot\..\..").Path
$BuildRoot = "C:\tmp\treepie-scanner-benchmark"
$BaselineExe = Join-Path $BuildRoot "baseline\baseline.exe"
$CurrentExe = Join-Path $BuildRoot "current\current.exe"

function Format-Number([double]$value)
{
    return $value.ToString("0.###", $Invariant)
}

function Parse-Number([string]$value)
{
    return [double]::Parse($value, $Invariant)
}

function Write-CsvInvariant($Rows, [string]$Path)
{
    $Rows | Export-Csv -LiteralPath $Path -NoTypeInformation -Encoding utf8
    $text = [IO.File]::ReadAllText($Path)
    $text = $text -replace "`r`n", "`n"
    [IO.File]::WriteAllText($Path, $text, [Text.UTF8Encoding]::new($false))
}

function Build-Benchmark([string]$Project, [string]$SourceRoot, [string]$OutDir, [string]$IntDir)
{
    & $MsBuild $Project /p:Configuration=Release /p:Platform=x64 /p:SourceRoot=$SourceRoot /p:OutDir=$OutDir /p:IntDir=$IntDir | Out-Host
    if ($LASTEXITCODE -ne 0) {
        throw "Benchmark build failed: $Project"
    }
}

function Invoke-Benchmark([hashtable]$Version, [hashtable]$Sample)
{
    $output = & $Version.exe $Sample.path $Runs
    if ($LASTEXITCODE -ne 0) {
        throw "Benchmark run failed: $($Version.name) $($Sample.id)"
    }

    foreach ($line in $output) {
        $parts = $line -split ","
        if ($parts[0] -eq "run") {
            [pscustomobject]@{
                timestamp = $script:Timestamp
                sample_id = $Sample.id
                category = $Sample.category
                drive = $Sample.drive
                media = $Sample.media
                path = $Sample.path
                version = $Version.name
                commit = $Version.commit
                run = [int]$parts[1]
                milliseconds = Format-Number (Parse-Number $parts[2])
                bytes_reported_by_scanner = [Int64]$parts[3]
                row_type = "run"
            }
        } elseif ($parts[0] -eq "summary") {
            [pscustomobject]@{
                timestamp = $script:Timestamp
                sample_id = $Sample.id
                category = $Sample.category
                drive = $Sample.drive
                media = $Sample.media
                path = $Sample.path
                version = $Version.name
                commit = $Version.commit
                runs = [int]$parts[2]
                min_ms = Format-Number (Parse-Number $parts[3])
                median_ms = Format-Number (Parse-Number $parts[4])
                max_ms = Format-Number (Parse-Number $parts[5])
                directories = [UInt64]$parts[6]
                files = [UInt64]$parts[7]
                max_depth = [UInt32]$parts[8]
                bytes_seen_by_counter = [UInt64]$parts[9]
                row_type = "summary"
            }
        }
    }
}

$Samples = @(
    @{ id = "D-tiny-treepie"; category = "small source tree"; drive = "D"; media = "SSD"; path = "D:\source\treepie" },
    @{ id = "D-small-agents-mgmt"; category = "small support repo"; drive = "D"; media = "SSD"; path = "D:\source\agents-mgmt" },
    @{ id = "D-medium-geowb"; category = "medium Python/source tree"; drive = "D"; media = "SSD"; path = "D:\source\github-geowb" },
    @{ id = "D-large-qgis"; category = "large broad source tree"; drive = "D"; media = "SSD"; path = "D:\source\github-qgis" },
    @{ id = "D-large-qt"; category = "large deep source tree"; drive = "D"; media = "SSD"; path = "D:\source\github-qt" },
    @{ id = "E-small-osgeo4w"; category = "small install tree"; drive = "E"; media = "HDD"; path = "E:\OSGeo4W" },
    @{ id = "E-medium-python311"; category = "deep install tree"; drive = "E"; media = "HDD"; path = "E:\Python311" },
    @{ id = "E-medium-nodejs"; category = "runtime install tree"; drive = "E"; media = "HDD"; path = "E:\nodejs" },
    @{ id = "E-large-anaconda3"; category = "large package tree"; drive = "E"; media = "HDD"; path = "E:\anaconda3" },
    @{ id = "E-large-stable-diffusion"; category = "large model/tool tree"; drive = "E"; media = "HDD"; path = "E:\StableDiffusion" }
) | Where-Object { Test-Path -LiteralPath $_.path -PathType Container }

$CurrentCommit = (& git -C $CurrentSourceRoot rev-parse --short HEAD).Trim()
if (& git -C $CurrentSourceRoot status --short) {
    $CurrentCommit = "$CurrentCommit+wide-internal-working-tree"
}

$Versions = @(
    @{ name = "baseline-pre-unicode"; exe = $BaselineExe; commit = "b1d1f1c" },
    @{ name = "unicode-wide-internal"; exe = $CurrentExe; commit = $CurrentCommit }
)

New-Item -ItemType Directory -Force -Path $BuildRoot | Out-Null
Build-Benchmark "$PSScriptRoot\baseline.vcxproj" $BaselineSourceRoot (Join-Path $BuildRoot "baseline\") (Join-Path $BuildRoot "baseline-obj\")
Build-Benchmark "$PSScriptRoot\current.vcxproj" $CurrentSourceRoot (Join-Path $BuildRoot "current\") (Join-Path $BuildRoot "current-obj\")

$script:Timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss zzz"
$RawRows = New-Object System.Collections.Generic.List[object]
$SummaryRows = New-Object System.Collections.Generic.List[object]

foreach ($sample in $Samples) {
    foreach ($version in $Versions) {
        $rows = Invoke-Benchmark $version $sample
        foreach ($row in $rows) {
            if ($row.row_type -eq "run") {
                $RawRows.Add($row)
            } else {
                $SummaryRows.Add($row)
            }
        }
    }
}

$RawPath = Join-Path $RepoRoot "$OutputPrefix-raw.csv"
$SummaryPath = Join-Path $RepoRoot "$OutputPrefix-summary.csv"
$ReportPath = Join-Path $RepoRoot "$OutputPrefix.md"
Write-CsvInvariant ($RawRows | Select-Object -ExcludeProperty row_type) $RawPath
Write-CsvInvariant ($SummaryRows | Select-Object -ExcludeProperty row_type) $SummaryPath

$report = New-Object System.Collections.Generic.List[string]
$report.Add("# TreePie Extended Scanner Benchmark")
$report.Add("")
$report.Add("Date: $script:Timestamp")
$report.Add("")
$report.Add('This benchmark compares the pre-Unicode scanner against the optimized Unicode scanner across SSD (`D:`) and HDD (`E:`) samples selected for different tree sizes, depths, and breadths.')
$report.Add("")
$report.Add("Versions:")
$report.Add("")
$report.Add('- `baseline-pre-unicode`: commit `b1d1f1c`.')
$report.Add("- ``unicode-wide-internal``: commit ``$CurrentCommit``.")
$report.Add("")
$report.Add("Method:")
$report.Add("")
$report.Add("- $Runs timed scanner-only runs per sample and implementation.")
$report.Add('- Each run links directly against `DirectoryNode` and `DirectoryScanner`; no UI rendering is included.')
$report.Add("- Each sample records category, media, directory count, file count, maximum depth, bytes, and min/median/max timings.")
$report.Add("- Median is the primary comparison value. Min/max remain visible because HDD timings can have large cache and seek outliers.")
$report.Add("")
$report.Add("Raw data files:")
$report.Add("")
$report.Add("- ``$OutputPrefix-summary.csv``")
$report.Add("- ``$OutputPrefix-raw.csv``")
$report.Add("")
$report.Add("## Summary")
$report.Add("")
$report.Add("| Sample | Category | Media | Dirs | Files | Depth | Baseline median ms | Unicode median ms | Unicode delta |")
$report.Add("|---|---|---|---:|---:|---:|---:|---:|---:|")

foreach ($group in ($SummaryRows | Group-Object sample_id | Sort-Object Name)) {
    $baseline = $group.Group | Where-Object version -eq "baseline-pre-unicode"
    $current = $group.Group | Where-Object version -eq "unicode-wide-internal"
    if ($baseline -and $current) {
        $baselineMedian = Parse-Number $baseline.median_ms
        $currentMedian = Parse-Number $current.median_ms
        $delta = (($currentMedian - $baselineMedian) / $baselineMedian) * 100.0
        $report.Add("| $($baseline.sample_id) | $($baseline.category) | $($baseline.media) | $($baseline.directories) | $($baseline.files) | $($baseline.max_depth) | $($baseline.median_ms) | $($current.median_ms) | $(Format-Number $delta)% |")
    }
}

$report.Add("")
$report.Add("## Per-Version Min/Median/Max")
$report.Add("")
$report.Add("| Sample | Version | Min ms | Median ms | Max ms | Bytes |")
$report.Add("|---|---|---:|---:|---:|---:|")
foreach ($row in ($SummaryRows | Sort-Object sample_id, version)) {
    $report.Add("| $($row.sample_id) | $($row.version) | $($row.min_ms) | $($row.median_ms) | $($row.max_ms) | $($row.bytes_seen_by_counter) |")
}

$text = $report -join "`n"
[IO.File]::WriteAllText($ReportPath, $text + "`n", [Text.UTF8Encoding]::new($false))
Write-Host "Wrote $ReportPath"
Write-Host "Wrote $SummaryPath"
Write-Host "Wrote $RawPath"
