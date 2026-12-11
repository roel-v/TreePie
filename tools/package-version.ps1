# Resolve the same Git-based version labels as UNHaRMED's BuildNumber tool.
function Get-TreePiePackageVersion {
    param([xml]$Document, [string]$BuildClass, [int]$CommitCount, [string]$Branch,
          [string]$CommitHash, [bool]$Clean)

    $parts = foreach ($field in 'major_version','minor_version','patchlevel') {
        $nodes = $Document.SelectNodes("/version/$field")
        $limit = if ($field -eq 'patchlevel') { 65535 } else { 255 }
        if ($nodes.Count -ne 1 -or $nodes[0].InnerText -notmatch '^(0|[1-9][0-9]*)$' -or
            [decimal]$nodes[0].InnerText -gt $limit) { throw "Invalid MSI version field '$field'." }
        $nodes[0].InnerText
    }
    $idNode = $Document.SelectNodes('/version/identifier')
    if ($idNode.Count -ne 1) { throw 'version.xml must contain one identifier element.' }
    $id = $idNode[0].InnerText.Trim()
    if ($id -cnotmatch '^(dev|(alpha|beta|rc)[1-9][0-9]*|)$') { throw "Invalid version identifier '$id'." }
    $base = $parts -join '.'
    $expected = if (!$id) { 'release' } elseif ($id -ceq 'dev') { 'snapshot' } else { 'milestone' }
    if ($BuildClass -eq 'auto') { $BuildClass = $expected }
    if ($BuildClass -eq 'local') {
        if (!$id) { throw 'Local builds require a development or milestone identifier.' }
    } else {
        if ($expected -ne $BuildClass -and !($expected -eq 'snapshot' -and $BuildClass -eq 'nightly')) {
            throw "Build class '$BuildClass' is incompatible with identifier '$id'."
        }
        if (!$Clean) { throw 'Official packages require a clean Git working tree and index. Use -BuildClass local for work in progress.' }
    }
    $label = $base
    if ($BuildClass -ne 'release') {
        $branchId = ($Branch -creplace '[^A-Za-z0-9]+','-').Trim('-')
        if (!$branchId) { $branchId = 'detached' }
        if ($CommitCount -lt 1) { throw 'Git commit count must be positive.' }
        $marker = if ($BuildClass -in 'local','milestone') { $id } else { $BuildClass.ToLowerInvariant() }
        $label = "$base-$marker-$CommitCount-$branchId-$($CommitHash.Substring(0,8))"
        if ($BuildClass -eq 'local') { $label += '-local' }
    }
    [pscustomobject]@{
        Label = $label
        MsiVersion = $base
    }
}
