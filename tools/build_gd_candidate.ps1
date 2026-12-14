[CmdletBinding()]
param([string] $FirmwareVersion = 'top-flying-wing-1.1.35-lj-v1')
$ErrorActionPreference = 'Stop'
if ($FirmwareVersion -cnotmatch '^top-flying-wing-[0-9]+\.[0-9]+\.[0-9]+-(lj-(v1|gd)|gd)$') {
    throw 'Expected -lj-v1, -lj-gd or a transition -gd version.'
}
$output = 'build/candidate-pair-' + [Guid]::NewGuid().ToString('N')
$v2Version = if ($FirmwareVersion.EndsWith('-gd')) { $FirmwareVersion -replace '-gd$', '-st' }
             else { $FirmwareVersion -replace '-v1$', '-v2' }
& python (Join-Path $PSScriptRoot 'build_paired_release.py') --version $v2Version --candidate $output
if ($LASTEXITCODE -ne 0) { throw 'Candidate pair failed.' }
