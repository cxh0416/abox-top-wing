[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $ServiceRoot,
    [ValidateSet('zt', 'lj')] [string] $Project = 'zt',
    [string] $Compiler = 'gcc'
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
& (Join-Path $root 'platform/tools/test_v4_product.ps1') -ProductRoot $root -ServiceRoot $ServiceRoot `
    -Product 'top_flying_wing' -PacketTest "test_mqtt_v4_$Project.exe" -IdentityTest "test_wing_enrollment_$Project.exe" `
    -LifecycleTest "test_wing_app_service_$Project.exe" -Compiler $Compiler
