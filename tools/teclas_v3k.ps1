# Manda teclas a la ventana del Vita3K de ESTE proyecto (por PID) y captura tras cada una.
# Uso: pwsh tools\teclas_v3k.ps1 -Id <PID> -Teclas X,Down,Down,X -Nombre v3k [-Cierra]
param([int]$Id, [string[]]$Teclas, [string]$Nombre = 'v3k', [int]$Espera = 900, [switch]$Cierra)
$ErrorActionPreference = 'Stop'; $r = Split-Path $PSScriptRoot
$Teclas = $Teclas -split ','
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type 'using System; using System.Runtime.InteropServices; public class V3 { public struct R{public int l,t,r,b;} [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out R r); [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr d,uint f); [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l); [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint c,uint t); }'
[void][V3]::SetProcessDPIAware()
$p = Get-Process -Id $Id; if ($p.Path -notlike "$r\work\vita3k\*") { throw "El proceso $Id no es el Vita3K de este proyecto" }
$h = $p.MainWindowHandle; $n = 0
function Save-Shot($f) { $c = New-Object V3+R; [void][V3]::GetClientRect($h, [ref]$c); $b = [Drawing.Bitmap]::new($c.r, $c.b); $g = [Drawing.Graphics]::FromImage($b); $d = $g.GetHdc(); [void][V3]::PrintWindow($h, $d, 3); $g.ReleaseHdc($d); $b.Save($f); $b.Dispose() }
foreach ($t in $Teclas) {
    $vk = [int][Windows.Forms.Keys]$t; $sc = [V3]::MapVirtualKey($vk, 0); $ext = if ($t -in 'Up', 'Down', 'Left', 'Right') { 1 -shl 24 } else { 0 }
    $l = 1 -bor ($sc -shl 16) -bor $ext
    [void][V3]::PostMessage($h, 0x100, [IntPtr]$vk, [IntPtr]$l); Start-Sleep -Milliseconds 100
    [void][V3]::PostMessage($h, 0x101, [IntPtr]$vk, [IntPtr]([int64]$l -bor 0xC0000000L)); Start-Sleep -Milliseconds $Espera
    Save-Shot "$r\work\capturas\${Nombre}_$n.png"; $n++
}
if ($Cierra) { Stop-Process -Id $Id }
"$n teclas mandadas"
