param(
    [Parameter(Mandatory)][string]$PluginVal,
    [ValidateSet('dev', 'release', 'relwithdebinfo')][string]$Preset = 'dev'
)
$ErrorActionPreference = 'Stop'
$validator = (Resolve-Path -LiteralPath $PluginVal).Path
$config = @{ dev = 'Debug'; release = 'Release'; relwithdebinfo = 'RelWithDebInfo' }[$Preset]
$bundle = Join-Path $PSScriptRoot "../build/$Preset/SampleSurf_artefacts/$config/VST3/SampleSurf.vst3"
if (-not (Test-Path -LiteralPath $bundle -PathType Container)) {
    throw "Build the $Preset VST3 before running pluginval."
}
& $validator --strictness-level 5 --sample-rates '44100,48000,88200,96000,192000' --validate $bundle
exit $LASTEXITCODE
