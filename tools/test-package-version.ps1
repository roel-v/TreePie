$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\package-version.ps1"

function Resolve-Fixture($id, $class, $clean = $true) {
    $document = [xml]"<version><major_version>1</major_version><minor_version>2</minor_version><patchlevel>3</patchlevel><identifier>$id</identifier></version>"
    Get-TreePiePackageVersion $document $class 42 'test/branch' 'fedcba9876543210' $clean
}

$source = '42-test-branch-fedcba98'
foreach ($case in @(
    @('dev','local',"1.2.3-dev-$source-local"),
    @('dev','snapshot',"1.2.3-snapshot-$source"),
    @('dev','nightly',"1.2.3-nightly-$source"),
    @('dev','auto',"1.2.3-snapshot-$source"),
    @('alpha1','milestone',"1.2.3-alpha1-$source"),
    @('beta2','auto',"1.2.3-beta2-$source"),
    @('rc1','local',"1.2.3-rc1-$source-local"),
    @('rc1','auto',"1.2.3-rc1-$source"),
    @('','release','1.2.3'),
    @('','auto','1.2.3')
)) {
    $result = Resolve-Fixture $case[0] $case[1]
    if ($result.Label -cne $case[2]) { throw "Unexpected label $($result.Label)" }
    if ($result.MsiVersion -ne '1.2.3') { throw "Unexpected MSI version $($result.MsiVersion)" }
}
foreach ($case in @(
    @('dev','release',$true), @('','local',$true), @('beta1','nightly',$true),
    @('dev','snapshot',$false), @('','auto',$false), @('rc0','milestone',$true)
)) {
    try { Resolve-Fixture $case[0] $case[1] $case[2] | Out-Null }
    catch { continue }
    throw "Accepted an invalid build request: $case"
}
Write-Output 'Package version tests passed.'
