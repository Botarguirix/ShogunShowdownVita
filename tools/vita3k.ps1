# Instala un VPK en el Vita3K de ESTE proyecto (work\vita3k), lo lanza, espera a las medidas,
# captura su ventana y lo cierra. Uso: pwsh tools\vita3k.ps1 [-Segundos 25] [-Nombre titulo] [-Dejar]
param([int]$Segundos = 25, [string]$Nombre = 'v3k', [switch]$Dejar, [string]$Vpk = 'build\vita_vm\shogun_pruebas.vpk')
# -Vpk: por defecto el de pruebas de la version maquina; el de jugar (build\...\shogun.vpk) no mira los archivos de prueba.
$id = if ($Vpk -like '*pruebas*') { 'SHGN00002' } else { 'SHGN00001' }
$ErrorActionPreference = 'Stop'
$r = Split-Path $PSScriptRoot; $v = "$r\work\vita3k"; $app = "$v\fs\ux0\app\$id"; $reg = "$v\fs\ux0\data\shogunshowdown\registro.txt"
New-Item -ItemType Directory -Force $app, "$r\work\capturas" | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem, System.Drawing
[IO.Compression.ZipFile]::ExtractToDirectory("$r\$Vpk", $app, $true)
if (Test-Path $reg) { Move-Item -Force $reg "$reg.anterior" }
$p = Start-Process "$v\emu\Vita3K.exe" -ArgumentList '--frontend', 'sdl', '-c', "`"$v\config.yml`"", '-r', $id -WorkingDirectory "$v\emu" -PassThru -RedirectStandardOutput "$v\salida.log" -RedirectStandardError "$v\error.log"
for ($i = 0; $i -lt $Segundos -and -not $p.HasExited; $i++) { Start-Sleep 1 }
if ($p.HasExited) { "SE CERRO SOLO (codigo $($p.ExitCode))" } else {
    Add-Type 'using System; using System.Runtime.InteropServices; public class VtCap { public struct R{public int l,t,r,b;} [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out R r); [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr d,uint f); [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }'
    [void][VtCap]::SetProcessDPIAware(); $p.Refresh(); $c = New-Object VtCap+R; [void][VtCap]::GetClientRect($p.MainWindowHandle, [ref]$c)
    $b = [Drawing.Bitmap]::new($c.r, $c.b); $g = [Drawing.Graphics]::FromImage($b); $d = $g.GetHdc(); [void][VtCap]::PrintWindow($p.MainWindowHandle, $d, 3); $g.ReleaseHdc($d)
    $b.Save("$r\work\capturas\$Nombre.png"); "captura: work\capturas\$Nombre.png"
    if ($Dejar) { "sigue abierto, PID $($p.Id)" } else { Stop-Process -Id $p.Id }
}
if (Test-Path $reg) { Get-Content $reg } else { 'SIN REGISTRO' }
