# Smoke test of the real UI (Windows). Usage: powershell -File smoke_ui.ps1 -Exe <path to the .exe>
# Launches the application, waits for its window, sends it keys (scramble, solve, expand, animations...), checks that it keeps
# responding and closes it with ESC, requiring exit code 0.
# Exit codes: 0 = success, 1 = failure, 77 = skipped ONLY when `--probe-gl` reports no display / no OpenGL 3.3 context (any other
# start-up failure, such as a crash or a missing DLL, is a failure).
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [int]$WindowWaitSec = 30,
    [string]$WorkDir = '',   # folder the application is launched from (default: a temporary folder unrelated to the executable)
    [string]$ExtraArgs = '',    # extra arguments for the application (for example --profile)
    [string]$CopyOutput = '',       # if given, saves the application's console output here
    [switch]$RequireCacheNextToExe   # installed package: after running, cache/ must exist next to the .exe and not in the working folder
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'smoke_common.ps1')

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Keys {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
    public const uint WM_KEYDOWN = 0x0100, WM_KEYUP = 0x0101;
    public static void Down(IntPtr h, int vk) {
        uint sc = MapVirtualKey((uint)vk, 0);
        PostMessage(h, WM_KEYDOWN, (IntPtr)vk, (IntPtr)(1 | (sc << 16)));
    }
    public static void Up(IntPtr h, int vk) {
        uint sc = MapVirtualKey((uint)vk, 0);
        PostMessage(h, WM_KEYUP, (IntPtr)vk, (IntPtr)(1 | (sc << 16) | (1u << 30) | (1u << 31)));
    }
    public static void Press(IntPtr h, int vk) {
        uint sc = MapVirtualKey((uint)vk, 0);
        IntPtr down = (IntPtr)(1 | (sc << 16));
        IntPtr up = (IntPtr)(1 | (sc << 16) | (1u << 30) | (1u << 31));
        PostMessage(h, WM_KEYDOWN, (IntPtr)vk, down);
        PostMessage(h, WM_KEYUP, (IntPtr)vk, up);
    }
}
'@

function Fail($msg) { Write-Host "FAIL: $msg"; if ($script:p -and -not $script:p.HasExited) { $script:p.Kill() }; exit 1 }

if (-not (Test-Path $Exe)) { Fail "executable not found: $Exe" }
Assert-GlAvailable $Exe   # 77 (skip) only for an identified environment condition; any other failure fails here
$output = Join-Path ([IO.Path]::GetTempPath()) ("smoke_" + [guid]::NewGuid().ToString('N') + ".txt")
if ($WorkDir -eq '') { $WorkDir = [IO.Path]::GetTempPath() }
$script:p = Start-Process -FilePath (Resolve-Path $Exe).Path -WorkingDirectory $WorkDir -ArgumentList (('--play ' + $ExtraArgs).Trim()) -PassThru -RedirectStandardOutput $output -WindowStyle Normal   # --play: no start menu
$null = $script:p.Handle   # without this, PowerShell 5.1 returns an empty ExitCode when the process ends

# 1) Window: if the process dies before opening it, there is no OpenGL 3.3 on this machine -> skipped
$deadline = (Get-Date).AddSeconds($WindowWaitSec)
$h = [IntPtr]::Zero
while ((Get-Date) -lt $deadline) {
    if ($p.HasExited) { $o = Get-Content -Raw -ErrorAction SilentlyContinue $output; Fail "the application ended before opening a window (exit code $($p.ExitCode), 0x$('{0:X}' -f $p.ExitCode)). Output: $o" }
    $p.Refresh()
    if ($p.MainWindowHandle -ne [IntPtr]::Zero) { $h = $p.MainWindowHandle; break }
    Start-Sleep -Milliseconds 200
}
if ($h -eq [IntPtr]::Zero) { Fail "the window did not appear within $WindowWaitSec s" }
if ($p.MainWindowTitle -ne "Rubik's Cube") { Fail "unexpected title: '$($p.MainWindowTitle)'" }
Write-Host "Window open: '$($p.MainWindowTitle)'"

function Send($name, $vk, $waitMs) {
    [Keys]::Press($h, $vk)
    Start-Sleep -Milliseconds $waitMs
    $p.Refresh()
    if ($p.HasExited) { Fail "the application closed after key $name (code $($p.ExitCode))" }
    if (-not $p.Responding) { Fail "the application stopped responding after key $name" }
    Write-Host "  key $name OK"
}

function Hold($name, $vk, $ms) {
    [Keys]::Down($h, $vk)
    Start-Sleep -Milliseconds $ms
    [Keys]::Up($h, $vk)
    Start-Sleep -Milliseconds 300
    $p.Refresh()
    if ($p.HasExited) { Fail "the application closed after holding key $name (code $($p.ExitCode))" }
    if (-not $p.Responding) { Fail "the application stopped responding after holding key $name" }
    Write-Host "  key $name held $ms ms OK"
}

# 2) Manual turns, scramble, solve (the solver works in the background: give it time and check that it does not freeze)
foreach ($k in @(@('Q', 0x51), @('W', 0x57), @('E', 0x45), @('R', 0x52), @('T', 0x54), @('Y', 0x59))) { Send $k[0] $k[1] 400 }
Send 'X (scramble)' 0x58 5000
Send 'Z (solve)' 0x5A 8000
# 2b) Lighting: modes (L: fixed -> flashlight -> orbit -> fixed), color (V) and off/on (K). The shader is compiled with
#     normals and light at startup; here every mode is cycled with the orbit running while the cube is turned at the same time.
foreach ($k in @(@('L (flashlight)', 0x4C), @('L (orbit)', 0x4C), @('V (color)', 0x56), @('V (color)', 0x56))) { Send $k[0] $k[1] 1200 }
Send 'Q (turn with the light orbiting)' 0x51 1500
Send 'K (light off)' 0x4B 800
Send 'K (light on)' 0x4B 800
Send 'L (fixed)' 0x4C 800
# 2c) Second light (TAB selects it, K turns it on), every light mode, manual movement with HELD keys (A/D, U/J, O/P),
#     and the options B (shadows and floor), H (relief) and G (attenuation), with turns in between so the scene changes.
Send 'TAB (select the 2nd light)' 0x09 600
Send 'K (turn on the 2nd light)' 0x4B 800
Send 'V (color of the 2nd light)' 0x56 600
foreach ($k in @(@('L (2nd: flashlight)', 0x4C), @('L (2nd: orbit)', 0x4C), @('L (2nd: manual)', 0x4C))) { Send $k[0] $k[1] 800 }
Hold 'D (light to the right)' 0x44 700
Hold 'U (light up)' 0x55 500
Hold 'O (light backwards)' 0x4F 500
Hold 'A (light to the left)' 0x41 1500   # longer than the range allows: it must stay bounded, not leave the scene
Send 'W (L turn with two lights)' 0x57 1500
foreach ($k in @(@('B (no shadows)', 0x42), @('B (with shadows)', 0x42), @('H (no relief)', 0x48), @('H (with relief)', 0x48), @('G (no attenuation)', 0x47), @('G (with attenuation)', 0x47))) { Send $k[0] $k[1] 700 }
Send 'TAB (back to the 1st light)' 0x09 500
Send 'K (turn off the 1st light)' 0x4B 700
Send 'K (turn on the 1st light)' 0x4B 700

# 2d) HUD and newer features: HDR (I), step-by-step solution (S), speed (+/-), views (4..7), automatic orbit (F),
#     help (F1), hide HUD (F2) and screenshot (F12). The screenshot is required to exist as a PNG next to the executable.
Send 'X (scramble for step by step)' 0x58 4500
Send 'S (compute the step-by-step solution)' 0x53 5000
foreach ($k in @(@('S (step 1)', 0x53), @('S (step 2)', 0x53))) { Send $k[0] $k[1] 900 }
Send 'I (no HDR)' 0x49 600
Send 'I (with HDR)' 0x49 600
Send '8 (colors: next skin)' 0x38 500
Send '8 (skin)' 0x38 500
Send '8 (skin)' 0x38 500
Send '8 (skin: back to classic)' 0x38 500
Send '9 (no sky)' 0x39 500
Send '9 (with sky)' 0x39 500
Send '0 (no bloom)' 0x30 500
Send '0 (with bloom)' 0x30 500
Send '+ (faster)' 0xBB 500
Send '- (slower)' 0xBD 500
foreach ($k in @(@('4 (front view)', 0x34), @('5 (isometric view)', 0x35), @('6 (top view)', 0x36), @('7 (back view)', 0x37))) { Send $k[0] $k[1] 1000 }
Send 'F (automatic orbit)' 0x46 1200
Send 'F (stop orbit)' 0x46 500
Send 'F1 (help)' 0x70 600
Send 'F1 (close help)' 0x70 400
Send 'F2 (hide HUD)' 0x71 500
Send 'F2 (show HUD)' 0x71 500
Send 'F12 (screenshot)' 0x7B 1500
$exeDir = Split-Path (Resolve-Path $Exe).Path
$captures = if (Test-Path (Join-Path $exeDir 'captures')) { Get-ChildItem (Join-Path $exeDir 'captures') -Filter 'capture_*.png' } else { @() }
if (@($captures).Count -lt 1) { Fail "F12 did not create any screenshot in $exeDir\captures" }
$header = [IO.File]::ReadAllBytes(@($captures)[-1].FullName)[0..3]
if (($header -join ',') -ne '137,80,78,71') { Fail "the screenshot is not a valid PNG" }
Write-Host "  PNG screenshot created: $(@($captures)[-1].Name)"

# 2e) Other cube sizes (F3 cycles them 3 -> 4 -> 5 -> 2 -> 3): turn, scramble, step by step, solve (2x2) and back to 3x3
Send 'F3 (4x4 cube)' 0x72 1200
foreach ($k in @(@('Q', 0x51), @('W', 0x57), @('E', 0x45))) { Send "$($k[0]) (4x4)" $k[1] 400 }
Send 'X (scramble the 4x4)' 0x58 3500
Send 'S (the 4x4 has no solver)' 0x53 600
Send 'F3 (5x5 cube)' 0x72 1200
Send 'X (scramble the 5x5)' 0x58 4500
Send 'F3 (2x2 cube)' 0x72 2500
Send 'X (scramble the 2x2)' 0x58 2500
Send 'S (2x2: compute the plan)' 0x53 800
Send 'S (2x2: one step)' 0x53 800
Send 'Z (2x2: solve)' 0x5A 4000
Send 'M (3x3 only: notice)' 0x4D 500
Send 'F3 (back to the 3x3)' 0x72 1500

# 3) Expansion, contraction, animations and separation
Send 'M (expand)' 0x4D 1500
Send 'N (contract)' 0x4E 1500
foreach ($k in @(@('1', 0x31), @('2', 0x32), @('3', 0x33))) { Send $k[0] $k[1] 1000 }
foreach ($k in @(@('1', 0x31), @('2', 0x32), @('3', 0x33))) { Send "$($k[0]) (stop)" $k[1] 500 }
Send 'SPACE (separation)' 0x20 1000

# 4) Exit: Esc opens the menu (it does not close the application) and menu key 4 quits
[Keys]::Press($h, 0x1B)
Start-Sleep -Milliseconds 800
$p.Refresh()
if ($p.HasExited) { Fail "ESC closed the application (it should open the menu)" }
[Keys]::Press($h, 0x34)
if (-not $p.WaitForExit(15000)) { Fail "it did not close with menu '4: Quit' within 15 s" }
if ($p.ExitCode -ne 0) { Fail "exit code $($p.ExitCode) (0 was expected)" }

# 5) Error messages on the application console
$text = Get-Content -Raw -ErrorAction SilentlyContinue $output
if ($CopyOutput -ne '') { Set-Content -Path $CopyOutput -Value $text }
Remove-Item $output -ErrorAction SilentlyContinue
foreach ($bad in @('Operation not performed', 'Unexpected error', 'Failed to', 'Could not')) {
    if ($text -and $text.Contains($bad)) { Fail "the console contains '$bad'" }
}
if ($RequireCacheNextToExe) {
    $cache = Join-Path (Split-Path (Resolve-Path $Exe).Path) 'cache'
    $n = if (Test-Path $cache) { (Get-ChildItem $cache -File).Count } else { 0 }
    if ($n -lt 1) { Fail "cache/ was not created next to the executable ($cache)" }
    if (Test-Path (Join-Path $WorkDir 'cache')) { Fail "cache/ was created in the working folder ($WorkDir): paths depend on the current directory" }
    Write-Host "  cache/ next to the executable: $n files; working folder clean"
}
Write-Host "SUCCESS: UI stable, exit 0"
exit 0
