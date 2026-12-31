# Captures the same animation situations (animation x logic step x window size) with a given RubikCube.exe, for
# before/after comparisons of the framing. Each picture is the scene only (no HUD) unless -WithHud is given.
# Usage: powershell -File tools/ux_capture_matrix.ps1 -Exe <RubikCube.exe> -OutDir <folder> [-WithHud]
# The frames are deterministic: with --capture and --animation every frame advances exactly one logic step (1/60 s).
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [switch]$WithHud
)
$ErrorActionPreference = 'Stop'
$exePath = (Resolve-Path $Exe).Path
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path
# (name, --animation value, logic steps to capture)
$cases = @(
    @('snake', 'snake', @(30, 400, 900, 1700)),
    @('breathing', 'breathing', @(14, 28, 42)),
    @('expansion', 'expansion', @(60, 150, 250, 400)),
    @('snake-breathing', 'snake,breathing', @(400, 900))
)
$windows = @(@('initial', '1100x720'), @('maximized', '1920x1040'))
$work = Join-Path ([IO.Path]::GetTempPath()) ("ux_capture_" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
try {
    Copy-Item $exePath $work
    Copy-Item (Join-Path (Split-Path $exePath) 'image') (Join-Path $work 'image') -Recurse
    $copy = Join-Path $work (Split-Path $exePath -Leaf)
    foreach ($w in $windows) {
        foreach ($c in $cases) {
            foreach ($frames in $c[2]) {
                $name = '{0}-{1}-f{2:0000}.png' -f $c[0], $w[0], $frames
                $arguments = @('--capture', '--play', '--animation', $c[1], '--frames', "$frames", '--window', $w[1])
                if ($WithHud) { $arguments += '--with-hud' }
                if (Test-Path (Join-Path $work 'captures')) { Remove-Item -Recurse -Force (Join-Path $work 'captures') }
                $p = Start-Process -FilePath $copy -ArgumentList $arguments -WorkingDirectory $work -PassThru -Wait -WindowStyle Minimized
                $png = Get-ChildItem (Join-Path $work 'captures') -Filter '*.png' -ErrorAction SilentlyContinue | Select-Object -First 1
                if ($p.ExitCode -ne 0 -or -not $png) { throw "capture failed for $name (exit $($p.ExitCode))" }
                Move-Item $png.FullName (Join-Path $OutDir $name) -Force
                Write-Host "  $name"
            }
        }
    }
} finally {
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
