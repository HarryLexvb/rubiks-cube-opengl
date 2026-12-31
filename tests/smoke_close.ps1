# Closing the window while background work is RUNNING (Windows). Usage: powershell -File smoke_close.ps1 -Exe <RubikCube.exe>
# The application runs with --trace-work: it prints "WORK ..." lines when the solver warm-up / a solve starts and ends, and
# close() prints what is still running at that moment ("WORK close warmup-active=N solve-active=N"). The test synchronises on
# those lines (bounded waits, no fixed sleeps) and FAILS unless it observed the promised condition:
#   1) warm-up: cold cache; wait for "WORK warmup-begin", send WM_CLOSE at once. Up to 5 attempts; every attempt must exit 0 within
#      20 s, and at least one must show "warmup-active=1" followed by "warmup-end cancelled" and "close-complete".
#      (A cold warm-up takes ~0.4 s, so an attempt can lose the race; that is why attempts are repeated and counted.)
#   2) solve: --solve-hold-ms 15000 keeps the solve worker waiting (cancellably) before the search, so the task is active
#      deterministically; scramble (X), press Z until "WORK solve-begin", WM_CLOSE. Must show "solve-active=1",
#      "solve-end cancelled", "close-complete" and exit 0 within 20 s.
# SCOPE: this proves that closing the window while a worker is active cancels and joins it without hanging. The cancellation of
# the search itself (inside solve_cube) is covered by the deterministic unit tests in tests/test_core_solver.cpp; here the search
# is not running because of the hold. Works on a private copy of the executable and image/.
# Exit codes: 0 success, 1 failure, 77 skipped only via `--probe-gl`.
param([Parameter(Mandatory = $true)][string]$Exe)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'smoke_common.ps1')
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class CloseKeys {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
    public static void Press(IntPtr h, int vk) {
        uint sc = MapVirtualKey((uint)vk, 0);
        PostMessage(h, 0x0100, (IntPtr)vk, (IntPtr)(1 | (sc << 16)));
        PostMessage(h, 0x0101, (IntPtr)vk, (IntPtr)(1 | (sc << 16) | (1u << 30) | (1u << 31)));
    }
    public static void Close(IntPtr h) { PostMessage(h, 0x0010, IntPtr.Zero, IntPtr.Zero); }   // WM_CLOSE
}
'@
if (-not (Test-Path $Exe)) { Stop-Smoke 1 "FAIL: executable not found: $Exe" }
Assert-GlAvailable $Exe

$exePath = (Resolve-Path $Exe).Path
$work = Join-Path ([IO.Path]::GetTempPath()) ("smoke_close_" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null

function Read-Log() {
    if (-not (Test-Path $script:log)) { return '' }
    $fs = [IO.File]::Open($script:log, 'Open', 'Read', 'ReadWrite')
    try { return (New-Object IO.StreamReader($fs)).ReadToEnd() } finally { $fs.Dispose() }
}
function Wait-Log([string]$Pattern, [int]$Seconds, [scriptblock]$Poll = $null) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while ((Get-Date) -lt $deadline) {
        if ((Read-Log) -match $Pattern) { return $true }
        if ($script:p.HasExited) { return ((Read-Log) -match $Pattern) }
        if ($Poll) { & $Poll }
        Start-Sleep -Milliseconds 20
    }
    return $false
}
function Start-App([string[]]$AppArgs) {
    $script:log = Join-Path $work ("out_" + [guid]::NewGuid().ToString('N') + ".txt")
    $script:p = Start-Process -FilePath $copy -ArgumentList $AppArgs -WorkingDirectory $work -PassThru -RedirectStandardOutput $script:log
    $null = $script:p.Handle
    $deadline = (Get-Date).AddSeconds(30)
    while ((Get-Date) -lt $deadline) {
        if ($script:p.HasExited) { Stop-Smoke 1 "FAIL: the application ended before opening a window (exit $($script:p.ExitCode))" }
        $script:p.Refresh()
        if ($script:p.MainWindowHandle -ne [IntPtr]::Zero) { return $script:p.MainWindowHandle }
        Start-Sleep -Milliseconds 50
    }
    Stop-Smoke 1 'FAIL: the window did not appear within 30 s'
}
function Expect-CleanExit($what) {
    if (-not $script:p.WaitForExit(20000)) { Stop-Smoke 1 "FAIL: $what - the application did not exit within 20 s of WM_CLOSE" }
    if ($script:p.ExitCode -ne 0) { Stop-Smoke 1 "FAIL: $what - exit code $($script:p.ExitCode), expected 0" }
}
function Clear-Cache() { Remove-Item (Join-Path $work 'cache') -Recurse -Force -ErrorAction SilentlyContinue }
try {
    Copy-Item $exePath $work
    Copy-Item (Join-Path (Split-Path $exePath) 'image') (Join-Path $work 'image') -Recurse
    $copy = Join-Path $work (Split-Path $exePath -Leaf)

    # 1) close during the cold warm-up
    $observed = 0
    for ($attempt = 1; $attempt -le 5; $attempt++) {
        Clear-Cache
        $h = Start-App @('--play', '--trace-work')
        if (-not (Wait-Log 'WORK warmup-begin' 30)) { Stop-Smoke 1 "FAIL: attempt ${attempt}: the warm-up never started (no 'WORK warmup-begin')" }
        [CloseKeys]::Close($h)
        Expect-CleanExit "warm-up attempt $attempt"
        $text = Read-Log
        $active = $text -match 'WORK close warmup-active=1'
        if ($active) {
            if ($text -notmatch 'WORK warmup-end cancelled') { Stop-Smoke 1 "FAIL: attempt ${attempt}: close found the warm-up active but it did not end as cancelled:`n$text" }
            if ($text -notmatch 'WORK close-complete') { Stop-Smoke 1 "FAIL: attempt ${attempt}: no 'WORK close-complete':`n$text" }
            $observed++
        }
        Write-Host "  warm-up attempt ${attempt}: exit 0, active at close = $([int]$active)"
        if ($observed -ge 1 -and $attempt -ge 2) { break }
    }
    if ($observed -lt 1) { Stop-Smoke 1 'FAIL: WM_CLOSE never found the warm-up active in 5 attempts: the test cannot demonstrate the promised condition' }

    # 2) close during a solve (the worker is held, so it is active for sure)
    $h = Start-App @('--play', '--trace-work', '--solve-hold-ms', '15000')
    Start-Sleep -Milliseconds 500
    [CloseKeys]::Press($h, 0x58)   # X: scramble (the turns must finish before a solve can start)
    $script:lastZ = Get-Date
    $pressZ = { if (((Get-Date) - $script:lastZ).TotalMilliseconds -ge 300) { $script:lastZ = Get-Date; [CloseKeys]::Press($h, 0x5A) } }
    if (-not (Wait-Log 'WORK solve-begin' 40 $pressZ)) { Stop-Smoke 1 "FAIL: the solve never started (no 'WORK solve-begin'):`n$(Read-Log)" }
    [CloseKeys]::Close($h)
    Expect-CleanExit 'close while solving'
    $text = Read-Log
    if ($text -notmatch 'WORK close warmup-active=\d solve-active=1') { Stop-Smoke 1 "FAIL: close did not find the solve active:`n$text" }
    if ($text -notmatch 'WORK solve-end cancelled') { Stop-Smoke 1 "FAIL: the solve did not end as cancelled:`n$text" }
    if ($text -notmatch 'WORK close-complete') { Stop-Smoke 1 "FAIL: no 'WORK close-complete':`n$text" }
    Write-Host '  close while solving: solve active at close, cancelled, joined, exit 0'
} finally {
    if ($script:p -and -not $script:p.HasExited) { $script:p.Kill() }
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
Write-Host 'SUCCESS: closing during warm-up and solve'
exit 0
