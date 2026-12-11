$ErrorActionPreference = 'Stop'
foreach ($tool in 'git', 'cmake', 'ninja', 'cl') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        throw "Missing $tool. See BUILD.md and launch an x64 Developer PowerShell."
    }
}
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
    throw 'Launch an x64 Developer PowerShell before configuring the Windows build.'
}
cmake --version
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ninja --version
exit $LASTEXITCODE
