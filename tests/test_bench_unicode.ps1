# Regression: solver_bench with TEMP/TMP pointing to a folder whose name has non-ASCII characters (n with tilde, and
# characters outside the ANSI code page). The cache path reaches the solver as UTF-8; before the fix the tool aborted (0xC0000409).
#   1) warmup --runs 1 : exit 0, "cache on disk: 12 files" (so the printed load time is a real cache load)
#   2) solve --count 3 --moves 20 : exit 0, 3 solved and verified
#   3) TEMP pointing to a folder that does not exist: exit 1 with a message (no crash / unhandled exception)
# The environment (TEMP/TMP) is restored in a finally block. Usage: powershell -File test_bench_unicode.ps1 -Exe <solver_bench.exe>
param([Parameter(Mandatory = $true)][string]$Exe)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path $Exe)) { Write-Host "FAIL: executable not found: $Exe"; exit 1 }
$exePath = (Resolve-Path $Exe).Path
$savedTemp = $env:TEMP
$savedTmp = $env:TMP
$unicodeName = 'bench-' + [char]0x00F1 + [char]0x00E1 + '-' + [char]0x65E5 + [char]0x672C + '-' + [char]0x0416
$base = Join-Path ([IO.Path]::GetTempPath()) ($unicodeName + '-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
$failures = @()

function Invoke-Bench([string[]]$BenchArgs) {
    $out = Join-Path $base 'out.txt'
    $err = Join-Path $base 'err.txt'
    $p = Start-Process -FilePath $exePath -ArgumentList $BenchArgs -WorkingDirectory $base -PassThru -NoNewWindow -RedirectStandardOutput $out -RedirectStandardError $err
    $null = $p.Handle
    if (-not $p.WaitForExit(180000)) { $p.Kill(); return @{ Code = -1; Out = 'timeout'; Err = '' } }
    return @{ Code = $p.ExitCode; Out = (Get-Content $out -Raw -Encoding UTF8); Err = (Get-Content $err -Raw -Encoding UTF8) }
}

try {
    New-Item -ItemType Directory -Path $base | Out-Null
    $tempDir = Join-Path $base 'temp'
    New-Item -ItemType Directory -Path $tempDir | Out-Null
    $env:TEMP = $tempDir
    $env:TMP = $tempDir
    Write-Host "TEMP/TMP = $tempDir"

    $r = Invoke-Bench @('warmup', '--runs', '1')
    if ($r.Code -ne 0) { $failures += "warmup exited with $($r.Code): $($r.Err)" }
    elseif ($r.Out -notmatch 'cache on disk: 12 files') { $failures += "warmup did not report 12 cache files: $($r.Out)" }
    else { Write-Host '  warmup: exit 0, 12 cache files' }

    $r = Invoke-Bench @('solve', '--count', '3', '--moves', '20', '--seed', '1')
    if ($r.Code -ne 0) { $failures += "solve exited with $($r.Code): $($r.Err)" }
    elseif ($r.Out -notmatch 'solved: 3 +failed/timed out: 0 +not verified as solved: 0') { $failures += "solve did not solve and verify 3 cubes: $($r.Out)" }
    else { Write-Host '  solve: exit 0, 3 solved and verified' }

    $env:TEMP = Join-Path $base 'does-not-exist'
    $env:TMP = $env:TEMP
    $r = Invoke-Bench @('warmup', '--runs', '1')
    if ($r.Code -ne 1) { $failures += "TEMP in a missing folder: exit $($r.Code), expected 1" }
    elseif (-not $r.Err) { $failures += 'TEMP in a missing folder: exit 1 without any message' }
    else { Write-Host '  missing TEMP: exit 1 with a message' }
} finally {
    $env:TEMP = $savedTemp
    $env:TMP = $savedTmp
    Remove-Item -Recurse -Force $base -ErrorAction SilentlyContinue
}
if ($env:TEMP -ne $savedTemp -or $env:TMP -ne $savedTmp) { $failures += 'the environment was not restored' }
if ($failures.Count -gt 0) { $failures | ForEach-Object { Write-Host "FAIL: $_" }; exit 1 }
Write-Host 'SUCCESS: solver_bench with a Unicode TEMP'
exit 0
