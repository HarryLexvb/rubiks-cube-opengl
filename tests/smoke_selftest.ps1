# Self test of the smoke-test harness: a start-up failure must FAIL and only the identified "no OpenGL" condition may SKIP.
# Usage: powershell -File smoke_selftest.ps1 -Exe <path to RubikCube.exe>
# Exit codes: 0 = harness behaves as specified, 1 = it does not.
param([Parameter(Mandatory = $true)][string]$Exe)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$work = Join-Path ([IO.Path]::GetTempPath()) ("smoke_selftest_" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
$failures = 0

function Run-Smoke([string]$script, [string]$exe, [string]$extra) {
    $psArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $here $script), '-Exe', $exe)
    if ($extra -ne '') { $psArgs += @('-ExtraArgs', $extra) }
    $p = Start-Process -FilePath powershell -ArgumentList $psArgs -PassThru -Wait -WindowStyle Hidden -RedirectStandardOutput (Join-Path $work 'out.txt')
    return $p.ExitCode
}
function Expect([string]$name, [int]$actual, [int]$expected) {
    if ($actual -eq $expected) { Write-Host "  ok   $name (exit $actual)" } else { Write-Host "  FAIL ${name}: exit $actual, expected $expected"; $script:failures++ }
}

# Stubs standing in for the application: they only answer --probe-gl (the first thing the smoke scripts run)
Set-Content -Path (Join-Path $work 'crash.bat') -Value '@exit /b -1073741515' -Encoding ASCII   # 0xC0000135: DLL not found
Set-Content -Path (Join-Path $work 'nogl.bat') -Value '@exit /b 77' -Encoding ASCII             # identified: no OpenGL context
Set-Content -Path (Join-Path $work 'silent_fail.bat') -Value '@exit /b 1' -Encoding ASCII

foreach ($smoke in @('smoke_ui.ps1', 'smoke_menu.ps1')) {
    Write-Host $smoke
    Expect 'crashing executable (DLL missing) fails'   (Run-Smoke $smoke (Join-Path $work 'crash.bat') '') 1
    Expect 'start-up failure exit 1 fails'              (Run-Smoke $smoke (Join-Path $work 'silent_fail.bat') '') 1
    Expect 'identified no-OpenGL condition skips'       (Run-Smoke $smoke (Join-Path $work 'nogl.bat') '') 77
    Expect 'missing executable fails'                   (Run-Smoke $smoke (Join-Path $work 'missing.exe') '') 1
}
# Real executable that passes the probe but refuses to start (invalid option, exit 2): must fail, not skip
$probe = Start-Process -FilePath (Resolve-Path $Exe).Path -ArgumentList '--probe-gl' -PassThru -Wait -WindowStyle Hidden
if ($probe.ExitCode -eq 0) {
    Write-Host 'real executable'
    Expect 'start-up failure after a good probe fails' (Run-Smoke 'smoke_ui.ps1' $Exe '--bogus-option') 1
} else {
    Write-Host "real executable probe exit $($probe.ExitCode): the real-executable case is not run on this machine"
}
Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
if ($failures -gt 0) { Write-Host "FAIL: $failures harness check(s) failed"; exit 1 }
Write-Host 'SUCCESS: smoke harness distinguishes skips from failures'
exit 0
