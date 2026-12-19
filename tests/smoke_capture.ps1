# --capture exit codes with a real OpenGL context (Windows). Usage: powershell -File smoke_capture.ps1 -Exe <path to RubikCube.exe>
#   1) writable destination: exit 0 and a valid PNG in captures/ next to the executable
#   2) unwritable destination (a FILE named "captures" next to the executable): exit 1 (before: the failure was ignored, exit 0)
# Works on a private copy of the executable and image/, so the build directory is never modified.
# Exit codes: 0 = success, 1 = failure, 77 = skipped ONLY when `--probe-gl` reports no display / no OpenGL 3.3 context.
param([Parameter(Mandatory = $true)][string]$Exe)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'smoke_common.ps1')
if (-not (Test-Path $Exe)) { Stop-Smoke 1 "FAIL: executable not found: $Exe" }
Assert-GlAvailable $Exe

$exePath = (Resolve-Path $Exe).Path
$work = Join-Path ([IO.Path]::GetTempPath()) ("smoke_capture_" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
try {
    Copy-Item $exePath $work
    Copy-Item (Join-Path (Split-Path $exePath) 'image') (Join-Path $work 'image') -Recurse
    $copy = Join-Path $work (Split-Path $exePath -Leaf)

    $p = Start-Process -FilePath $copy -ArgumentList '--capture', '--frames', '3' -WorkingDirectory $work -PassThru -Wait -WindowStyle Minimized
    if ($p.ExitCode -ne 0) { Stop-Smoke 1 "FAIL: --capture with a writable destination exited with $($p.ExitCode), expected 0" }
    $png = Get-ChildItem (Join-Path $work 'captures') -Filter '*.png' -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $png) { Stop-Smoke 1 'FAIL: no PNG was written to captures/' }
    $header = [IO.File]::ReadAllBytes($png.FullName)[0..3]
    if (($header -join ',') -ne '137,80,78,71') { Stop-Smoke 1 'FAIL: the screenshot is not a valid PNG' }
    Write-Host "  writable destination: exit 0, $($png.Name) is a PNG"

    Remove-Item -Recurse -Force (Join-Path $work 'captures')
    Set-Content -Path (Join-Path $work 'captures') -Value 'not a directory'
    $p = Start-Process -FilePath $copy -ArgumentList '--capture', '--frames', '3' -WorkingDirectory $work -PassThru -Wait -WindowStyle Minimized
    if ($p.ExitCode -ne 1) { Stop-Smoke 1 "FAIL: --capture with an unwritable destination exited with $($p.ExitCode), expected 1" }
    Write-Host '  unwritable destination: exit 1'
} finally {
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
Write-Host 'SUCCESS: --capture exit codes'
exit 0
