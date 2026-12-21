# Installs the Qt that Mirante Pages builds with, on Windows, with aqtinstall
# through uvx (https://docs.astral.sh/uv/). Qt goes into $env:QT_ROOT, a Qt
# folder shared between projects and worktrees, or else .qt\ in this checkout,
# which Git ignores. Keep $QtVersion in step with setup.sh and the workflows in
# .github\workflows. See BUILDING.md.
#
#   pwsh -File scripts/setup.ps1

$ErrorActionPreference = 'Stop'

$QtVersion = '6.10.3'
$QtModules = @('qtwebengine', 'qtwebchannel', 'qtpositioning', 'qtimageformats')

if ($env:QT_ROOT) {
    $root = $env:QT_ROOT
} else {
    $root = Join-Path (Split-Path -Parent $PSScriptRoot) '.qt'
}

$qt = Join-Path $root "$QtVersion\msvc2022_64"
# Qt WebEngine, and the WebP plugin of qtimageformats, which older setups left
# out: without it WebP icons read as null images.
$marker = Join-Path $qt 'lib\cmake\Qt6WebEngineWidgets\Qt6WebEngineWidgetsConfig.cmake'
$webp = Join-Path $qt 'plugins\imageformats\qwebp.dll'
if ((Test-Path $marker) -and (Test-Path $webp)) {
    Write-Host "Qt $QtVersion is already in $qt."
} else {
    if (-not (Get-Command uvx -ErrorAction SilentlyContinue)) {
        Write-Error 'uvx is missing: install uv (https://docs.astral.sh/uv/), or Qt by hand as BUILDING.md says.'
    }
    & uvx --from aqtinstall aqt install-qt windows desktop $QtVersion win64_msvc2022_64 -O $root -m @QtModules
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host ''
Write-Host 'Set QT_ROOT_DIR before configuring, for example for your user:'
Write-Host "    [Environment]::SetEnvironmentVariable('QT_ROOT_DIR', '$qt', 'User')"
Write-Host 'After a change of QT_ROOT_DIR, configure with --fresh: CMake keeps the Qt it found.'
