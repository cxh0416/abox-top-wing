[CmdletBinding()]
param(
    [Parameter(Mandatory)] [Alias('-project')] [ValidateSet('zt', 'lj')] [string] $Project,
    [ValidateSet('Release')] [string] $Configuration = 'Release',
    [Alias('Version', '-version')] [string] $FirmwareVersion
)
$ErrorActionPreference = 'Stop'
$options = @('--project', $Project, '--formal')
if ($PSBoundParameters.ContainsKey('FirmwareVersion')) { $options += @('--version', $FirmwareVersion) }
& python (Join-Path $PSScriptRoot 'build_paired_release.py') @options
if ($LASTEXITCODE -ne 0) { throw 'Paired release failed.' }
