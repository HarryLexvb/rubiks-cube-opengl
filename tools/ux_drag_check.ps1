# Real-window check of the mouse: a CONTINUOUS drag with the real cursor (Win32 SetCursorPos / mouse_event), with F12
# screenshots before and after, and a pixel comparison. Two drags are checked:
#   1) press on a sticker and drag  -> the layer turns (the picture changes only at the cube, the cube is not solved)
#   2) press on empty space and drag -> the camera orbits (the picture changes, the cube is still solved)
# Usage: powershell -File tools/ux_drag_check.ps1 -Exe <RubikCube.exe> [-OutDir <folder>]
# It needs an interactive desktop (the window must be visible and in front) and moves the real mouse for ~3 s.
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutDir = ''
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Win {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr e);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
}
'@
[void][Win]::SetProcessDPIAware()
$exePath = (Resolve-Path $Exe).Path
$work = Join-Path ([IO.Path]::GetTempPath()) ("ux_drag_" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
if ($OutDir) { New-Item -ItemType Directory -Force -Path $OutDir | Out-Null; $OutDir = (Resolve-Path $OutDir).Path }
function Press-Key([byte]$vk) { [Win]::keybd_event($vk, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60; [Win]::keybd_event($vk, 0, 2, [UIntPtr]::Zero) }
function Shot($dir, $name) {
    $before = @(Get-ChildItem $dir -Filter '*.png' -ErrorAction SilentlyContinue)
    Press-Key 0x7B   # F12
    for ($i = 0; $i -lt 40; $i++) {
        Start-Sleep -Milliseconds 100
        $now = @(Get-ChildItem $dir -Filter '*.png' -ErrorAction SilentlyContinue)
        if ($now.Count -gt $before.Count) { break }
    }
    $new = Get-ChildItem $dir -Filter '*.png' | Sort-Object LastWriteTime | Select-Object -Last 1
    if (-not $new -or $new.Name -in ($before | ForEach-Object Name)) { throw "no screenshot for $name" }
    $dest = Join-Path $work ($name + '.png'); Move-Item $new.FullName $dest -Force
    if ($OutDir) { Copy-Item $dest (Join-Path $OutDir ($name + '.png')) -Force }
    return $dest
}
function Changed($a, $b, [int]$x0, [int]$y0, [int]$x1, [int]$y1) {   # fraction of pixels that differ in a rectangle
    $ba = [Drawing.Bitmap]::new($a); $bb = [Drawing.Bitmap]::new($b); $diff = 0; $total = 0
    try {
        for ($y = $y0; $y -lt [Math]::Min($y1, $ba.Height); $y += 3) { for ($x = $x0; $x -lt [Math]::Min($x1, $ba.Width); $x += 3) {
            $p = $ba.GetPixel($x, $y); $q = $bb.GetPixel($x, $y); $total++
            if ([Math]::Abs($p.R - $q.R) + [Math]::Abs($p.G - $q.G) + [Math]::Abs($p.B - $q.B) -gt 60) { $diff++ } } }
    } finally { $ba.Dispose(); $bb.Dispose() }
    return [double]$diff / [Math]::Max(1, $total)
}
function Drag($x0, $y0, $dx, $dy, $steps) {
    [void][Win]::SetCursorPos($x0, $y0); Start-Sleep -Milliseconds 150
    [Win]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)   # left down
    for ($i = 1; $i -le $steps; $i++) { [void][Win]::SetCursorPos([int]($x0 + $dx * $i / $steps), [int]($y0 + $dy * $i / $steps)); Start-Sleep -Milliseconds 16 }
    [Win]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)   # left up
}
$results = @(); $proc = $null
try {
    Copy-Item $exePath $work; Copy-Item (Join-Path (Split-Path $exePath) 'image') (Join-Path $work 'image') -Recurse
    $copy = Join-Path $work (Split-Path $exePath -Leaf)
    $proc = Start-Process -FilePath $copy -ArgumentList @('--play', '--window', '1100x720') -WorkingDirectory $work -PassThru
    $hwnd = [IntPtr]::Zero
    for ($i = 0; $i -lt 100 -and $hwnd -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $proc.Refresh(); $hwnd = $proc.MainWindowHandle }
    if ($hwnd -eq [IntPtr]::Zero) { throw 'the window did not appear' }
    Start-Sleep -Milliseconds 1500; [void][Win]::SetForegroundWindow($hwnd); Start-Sleep -Milliseconds 500
    $r = New-Object Win+RECT; [void][Win]::GetClientRect($hwnd, [ref]$r)
    $o = New-Object Win+POINT; [void][Win]::ClientToScreen($hwnd, [ref]$o)
    $W = $r.R; $H = $r.B
    $shots = Join-Path $work 'captures'; New-Item -ItemType Directory -Force $shots | Out-Null
    Press-Key 0x71   # F2: hide the HUD, the cube is then centered and the drag area is clear
    Start-Sleep -Milliseconds 800
    $s0 = Shot $shots '0_start'
    # 1) background drag: from the top-left corner region of the scene, orbit
    Drag ($o.X + 60) ($o.Y + 80) 260 40 40
    Start-Sleep -Milliseconds 500
    $s1 = Shot $shots '1_after_background_drag'
    $orbit = Changed $s0 $s1 0 0 $W $H
    $results += [pscustomobject]@{ Check = 'background drag orbits the camera'; Changed = ('{0:P1}' -f $orbit); Pass = ($orbit -gt 0.05) }
    # 2) sticker drag: press on a sticker of the TOP row of the red face and drag horizontally (the top layer turns; a drag
    #    along the middle row would be the middle slice, which cannot turn)
    Press-Key 0x24   # Home: frame the view again, the cube returns to a known place
    Start-Sleep -Milliseconds 1500
    $s2 = Shot $shots '2_before_sticker_drag'
    Drag ($o.X + [int]($W * 0.455)) ($o.Y + [int]($H * 0.28)) 140 0 30
    Start-Sleep -Milliseconds 1200   # the turn animates
    $s3 = Shot $shots '3_after_sticker_drag'
    $cx = [int]($W * 0.25); $cy = [int]($H * 0.15)
    $turned = Changed $s2 $s3 $cx $cy ($W - $cx) ($H - $cy)
    $corner = Changed $s2 $s3 0 0 40 40
    $results += [pscustomobject]@{ Check = 'sticker drag changes the cube, not the camera/background'; Changed = ('cube area {0:P1}, corner {1:P1}' -f $turned, $corner); Pass = ($turned -gt 0.01 -and $corner -lt 0.02) }
} finally {
    if ($proc -and -not $proc.HasExited) { $proc.CloseMainWindow() | Out-Null; Start-Sleep -Milliseconds 500; if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force } }
    Start-Sleep -Milliseconds 300
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
$results | Format-Table -AutoSize | Out-String | Write-Host
if (@($results | Where-Object { -not $_.Pass }).Count -gt 0) { Write-Host 'DRAG CHECK: FAILED'; exit 1 }
Write-Host 'DRAG CHECK: passed'
