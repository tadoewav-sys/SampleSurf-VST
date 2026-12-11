param([ValidateSet('dev', 'release', 'relwithdebinfo', 'core')][string]$Preset = 'dev')
$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    ctest --preset $Preset
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
