[CmdletBinding()]
param(
    [Parameter(Mandatory)] [Alias('-project')] [ValidateSet('zt', 'lj')] [string] $Project,
    [Alias('Version', '-version')] [string] $FirmwareVersion
)
$ErrorActionPreference = 'Stop'
$output = 'build/candidate-' + $Project + '-' + [Guid]::NewGuid().ToString('N')
$options = @('--project', $Project, '--candidate', $output)
if ($PSBoundParameters.ContainsKey('FirmwareVersion')) {
    if ($FirmwareVersion -cnotmatch "^top-flying-wing-[0-9]+\.[0-9]+\.[0-9]+-$Project-(v1|gd)$") {
        throw "Expected -$Project-v1 or -$Project-gd."
    }
    $v2Version = $FirmwareVersion -creplace '-gd$', '-st' -creplace '-v1$', '-v2'
    $options += @('--version', $v2Version)
}
& python (Join-Path $PSScriptRoot 'build_paired_release.py') @options
if ($LASTEXITCODE -ne 0) { throw 'Candidate pair failed.' }
