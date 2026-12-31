# Records a short real demonstration of the application (Windows, needs ffmpeg in PATH): starts the program in free play, scrambles
# the cube (X), lets it be solved (Z) and writes an animated GIF. The keys are posted to the window exactly like tests/smoke_ui.ps1.
# Usage: powershell -File tools/record_demo.ps1 -Exe build/RubikCube.exe -Out docs/demo.gif
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Out = 'docs/demo.gif',
    [int]$Seconds = 18,
    [int]$Width = 640,
    [int]$Fps = 12
)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class DemoKeys {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
    public static void Press(IntPtr h, int vk) {
        uint sc = MapVirtualKey((uint)vk, 0);
        PostMessage(h, 0x0100, (IntPtr)vk, (IntPtr)(1 | (sc << 16)));
        PostMessage(h, 0x0101, (IntPtr)vk, (IntPtr)(1 | (sc << 16) | (1u << 30) | (1u << 31)));
    }
}
'@
if (-not (Get-Command ffmpeg -ErrorAction SilentlyContinue)) { throw 'ffmpeg not found in PATH' }
$exePath = (Resolve-Path $Exe).Path
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('demo_' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tmp | Out-Null
$app = Start-Process -FilePath $exePath -ArgumentList '--play' -WorkingDirectory $tmp -PassThru
try {
    $h = [IntPtr]::Zero
    for ($i = 0; $i -lt 150 -and $h -eq [IntPtr]::Zero; $i++) { $app.Refresh(); $h = $app.MainWindowHandle; Start-Sleep -Milliseconds 200 }
    if ($h -eq [IntPtr]::Zero) { throw 'the window did not appear' }
    Start-Sleep -Seconds 3   # tables load in the background
    $mp4 = Join-Path $tmp 'demo.mp4'
    $rec = Start-Process -FilePath ffmpeg -PassThru -WindowStyle Hidden -ArgumentList @('-y', '-f', 'gdigrab', '-framerate', '30', '-i', ('"title=Rubik''s Cube"'), '-t', $Seconds, '-pix_fmt', 'yuv420p', $mp4)
    Start-Sleep -Seconds 2
    [DemoKeys]::Press($h, 0x58)   # X: scramble
    Start-Sleep -Seconds 7
    [DemoKeys]::Press($h, 0x5A)   # Z: solve
    $null = $rec.WaitForExit(($Seconds + 30) * 1000)
} finally {
    if (-not $app.HasExited) { $app.Kill() }
}
if (-not (Test-Path $mp4)) { throw 'ffmpeg did not produce the recording' }
$palette = Join-Path $tmp 'palette.png'
& ffmpeg -y -loglevel error -i $mp4 -vf "fps=$Fps,scale=${Width}:-1:flags=lanczos,palettegen" $palette
& ffmpeg -y -loglevel error -i $mp4 -i $palette -lavfi "fps=$Fps,scale=${Width}:-1:flags=lanczos [x]; [x][1:v] paletteuse" $Out
Remove-Item -Recurse -Force $tmp
Write-Host "Wrote $Out ($([math]::Round((Get-Item $Out).Length / 1MB, 2)) MB)"
