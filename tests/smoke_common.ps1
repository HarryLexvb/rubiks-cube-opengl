# Shared by smoke_ui.ps1 and smoke_menu.ps1 (dot-sourced).
# Exit-code contract (see src/app/exit_codes.h): 0 ok, 1 failure, 2 invalid command line, 77 = environment cannot provide a
# window / OpenGL 3.3 context. Only the explicit probe below may produce a skip: if the application dies at start-up for
# any other reason (missing DLL, crash, bad exit code) the smoke test FAILS.

function Stop-Smoke([int]$code, [string]$message) {
    Write-Host $message
    if ($script:p -and -not $script:p.HasExited) { $script:p.Kill() }
    exit $code
}

# Runs "<exe> --probe-gl" and decides: 0 -> continue, 77 -> SKIPPED (identified environment condition), anything else -> FAIL.
function Assert-GlAvailable([string]$Exe, [int]$TimeoutSec = 60) {
    $out = Join-Path ([IO.Path]::GetTempPath()) ("probe_" + [guid]::NewGuid().ToString('N') + ".txt")
    $err = $out + '.err'
    $probe = Start-Process -FilePath (Resolve-Path $Exe).Path -ArgumentList '--probe-gl' -WorkingDirectory ([IO.Path]::GetTempPath()) `
        -PassThru -RedirectStandardOutput $out -RedirectStandardError $err -WindowStyle Hidden
    $null = $probe.Handle
    if (-not $probe.WaitForExit($TimeoutSec * 1000)) {
        $probe.Kill()
        Stop-Smoke 1 "FAIL: --probe-gl did not finish within $TimeoutSec s"
    }
    $code = $probe.ExitCode
    $text = ((Get-Content -Raw -ErrorAction SilentlyContinue $out) + (Get-Content -Raw -ErrorAction SilentlyContinue $err))
    Remove-Item $out, $err -ErrorAction SilentlyContinue
    if ($code -eq 0) { Write-Host ("Probe: " + ($text -split "`n" | Where-Object { $_ -like 'PROBE-GL OK*' } | Select-Object -First 1)); return }
    if ($code -eq 77) { Stop-Smoke 77 "SKIPPED: no display or no OpenGL 3.3 context on this machine (--probe-gl exit 77). $text" }
    Stop-Smoke 1 ("FAIL: --probe-gl failed with exit code $code (0x{0:X}); this is not a skip.`n$text" -f $code)
}
