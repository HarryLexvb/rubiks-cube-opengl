# Smoke test of the start menu, the key list and the tutorial (Windows). Usage: powershell -File smoke_menu.ps1 -Exe <path to the .exe>
# Launches the application WITHOUT arguments (it starts in the menu), then goes through: Keys and shortcuts -> back -> View tutorial (chapter 1) ->
# tutorial steps (Enter, Backspace, the user's Q key) -> Esc to the menu -> Continue (game) -> Esc -> Quit, and requires
# that the application keeps responding at every step and ends with code 0.
# Exit codes: 0 = success, 1 = failure, 77 = skipped ONLY when `--probe-gl` reports no display / no OpenGL 3.3 context (any other
# start-up failure, such as a crash or a missing DLL, is a failure).
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [int]$WindowWaitSec = 30,
    [string]$ExtraArgs = '',     # extra arguments for the application (for example --profile)
    [string]$CopyOutput = ''    # if given, saves the application's console output here
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'smoke_common.ps1')

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class MenuKeys {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
    public const uint WM_KEYDOWN = 0x0100, WM_KEYUP = 0x0101;
    public static void Press(IntPtr h, int vk) {
        uint sc = MapVirtualKey((uint)vk, 0);
        PostMessage(h, WM_KEYDOWN, (IntPtr)vk, (IntPtr)(1 | (sc << 16)));
        PostMessage(h, WM_KEYUP, (IntPtr)vk, (IntPtr)(1 | (sc << 16) | (1u << 30) | (1u << 31)));
    }
}
'@

function Fail($msg) { Write-Host "FAIL: $msg"; if ($script:p -and -not $script:p.HasExited) { $script:p.Kill() }; exit 1 }

if (-not (Test-Path $Exe)) { Fail "executable not found: $Exe" }
Assert-GlAvailable $Exe   # 77 (skip) only for an identified environment condition; any other failure fails here
$output = Join-Path ([IO.Path]::GetTempPath()) ("smoke_menu_" + [guid]::NewGuid().ToString('N') + ".txt")
$processArgs = @{}
if ($ExtraArgs -ne '') { $processArgs['ArgumentList'] = $ExtraArgs }
$script:p = Start-Process @processArgs -FilePath (Resolve-Path $Exe).Path -WorkingDirectory ([IO.Path]::GetTempPath()) -PassThru -RedirectStandardOutput $output -WindowStyle Normal
$null = $script:p.Handle

$deadline = (Get-Date).AddSeconds($WindowWaitSec)
$h = [IntPtr]::Zero
while ((Get-Date) -lt $deadline) {
    if ($p.HasExited) { $o = Get-Content -Raw -ErrorAction SilentlyContinue $output; Fail "the application ended before opening a window (exit code $($p.ExitCode), 0x$('{0:X}' -f $p.ExitCode)). Output: $o" }
    $p.Refresh()
    if ($p.MainWindowHandle -ne [IntPtr]::Zero) { $h = $p.MainWindowHandle; break }
    Start-Sleep -Milliseconds 200
}
if ($h -eq [IntPtr]::Zero) { Fail "the window did not appear within $WindowWaitSec s" }
Write-Host "Window open: '$($p.MainWindowTitle)' (the menu should be showing)"
Start-Sleep -Milliseconds 1500

function Send($name, $vk, $waitMs) {
    [MenuKeys]::Press($h, $vk)
    Start-Sleep -Milliseconds $waitMs
    $p.Refresh()
    if ($p.HasExited) { Fail "the application closed after '$name' (code $($p.ExitCode))" }
    if (-not $p.Responding) { Fail "the application stopped responding after '$name'" }
    Write-Host "  $name OK"
}

# In the menu the game keys must do nothing, and Esc must not close the application when there is no game
Send 'Q in the menu (must not turn anything or close)' 0x51 500
Send 'Esc in the start menu (does not close)' 0x1B 600
Send '2: Keys and shortcuts' 0x32 1000
Send 'Esc: back to the menu' 0x1B 600
Send '3: View tutorial (chapter list)' 0x33 800
Send 'Esc: back from the submenu' 0x1B 600
Send '3: View tutorial' 0x33 600
Send '1: chapter 1 (cube turns)' 0x31 6000
# Tutorial: informational steps with Enter, back with Backspace and the user's Q key in step 3
Send 'Enter: next step' 0x0D 1500
Send 'Backspace: previous step' 0x08 1500
Send 'Enter: next step' 0x0D 1500
Send 'Enter: the Q key step' 0x0D 6500
Send 'User Q (completes the step)' 0x51 2500
Send 'Esc: leave the tutorial to the menu' 0x1B 1200
Send '1: Continue (free play)' 0x31 1200
Send 'Q in the game' 0x51 800
Send 'F1 (key list in the game)' 0x70 600
Send 'F1 (close)' 0x70 400

# Esc opens the menu (it does not close) and 4 quits
[MenuKeys]::Press($h, 0x1B)
Start-Sleep -Milliseconds 800
$p.Refresh()
if ($p.HasExited) { Fail "Esc in the game closed the application (it should open the menu)" }
[MenuKeys]::Press($h, 0x34)
if (-not $p.WaitForExit(15000)) { Fail "it did not close with '4: Quit' within 15 s" }
if ($p.ExitCode -ne 0) { Fail "exit code $($p.ExitCode) (0 was expected)" }

$text = Get-Content -Raw -ErrorAction SilentlyContinue $output
if ($CopyOutput -ne '') { Set-Content -Path $CopyOutput -Value $text }
Remove-Item $output -ErrorAction SilentlyContinue
foreach ($bad in @('Operation not performed', 'Unexpected error', 'Failed to', 'Could not')) {
    if ($text -and $text.Contains($bad)) { Fail "the console contains '$bad'" }
}
Write-Host "SUCCESS: menu, keys and tutorial stable, exit 0"
exit 0
