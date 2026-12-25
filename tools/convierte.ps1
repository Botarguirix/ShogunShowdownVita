# Convertidor: a partir de TU copia de Steam prepara el VPK personal y la carpeta de datos para la Vita.
# Uso: pwsh tools/convierte.ps1 [-Juego "<carpeta Shogun Showdown de Steam>"] [-Salida "<carpeta nueva>"]
# No cambia nada en la carpeta del juego. El resultado lleva partes del juego: es solo para ti, no lo compartas.
param([string]$Juego = 'C:\Program Files (x86)\Steam\steamapps\common\Shogun Showdown', [string]$Salida = '')
$ErrorActionPreference = 'Stop'; $r = Split-Path $PSScriptRoot; if (-not $Salida) { $Salida = "$r\build\entrega" }
function Falta($t) { Write-Host "ERROR: $t" -ForegroundColor Red; exit 1 }
$d = "$Juego\ShogunShowdown_Data"
if (-not (Test-Path "$d\level0")) { Falta "no encuentro el juego en '$Juego'. Indica la carpeta con -Juego." }
if ((Get-FileHash "$d\Managed\Assembly-CSharp.dll").Hash -ne '5A8F16801410E4AD3E3D510443FDCE2875110CE3C7E243F1DDC83D3294BCE8F0') { Falta 'esta no es la version 1.0.2.1 del juego (build 20620547); el port solo se ha probado con esa.' }
$bash = @("$env:ProgramFiles\Git\bin\bash.exe", 'C:\msys64\usr\bin\bash.exe') | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $bash) { Falta 'falta Git para Windows (o MSYS2).' }
$py = if ($env:PYTHON) { $env:PYTHON } else { try { (py -3 -c 'import sys;print(sys.executable)').Trim() } catch { Falta 'falta Python 3.' } }
$sdk = if ($env:VITASDK) { $env:VITASDK } else { 'C:/vitasdk' }
if (-not (Test-Path "$sdk\bin\arm-vita-eabi-g++.exe")) { Falta "falta VitaSDK en '$sdk' (o indica su carpeta en la variable VITASDK)." }
if (-not (Test-Path 'C:\msys64\ucrt64\bin\cmake.exe') -and -not (Get-Command cmake -ErrorAction SilentlyContinue)) { Falta 'faltan CMake y Ninja.' }
if (Test-Path $Salida) { if (Get-ChildItem $Salida -Force | Select-Object -First 1) { Falta "la carpeta '$Salida' ya tiene cosas. Vaciala o elige otra con -Salida." } }

Write-Host '1/3 Traduciendo y compilando (unos minutos)...'
$env:SHOGUN_DATOS = $d -replace '\\', '/'; $env:PYTHON = $py -replace '\\', '/'; $env:VITASDK = $sdk -replace '\\', '/'
Push-Location $r; try { & $bash tools/compila.sh vita *> "$r\convierte.log"; $c = $LASTEXITCODE } finally { Pop-Location }
if ($c -or -not (Test-Path "$r\build\vita\shogun.vpk")) { Falta 'no se pudo compilar; mira convierte.log.' }

Write-Host '2/3 Copiando los datos del juego...'
$v = "$Salida\ux0_data\shogunshowdown\ShogunShowdown_Data"; New-Item -ItemType Directory -Force $v | Out-Null
Get-ChildItem $d -File | Where-Object { $_.Name -match '^(globalgamemanagers|level|resources|sharedassets)' -and $_.Name -notlike '*.assets.resS' } | Copy-Item -Destination $v
Copy-Item "$d\StreamingAssets" $v -Recurse
Write-Host '3/3 Preparando sonido e imagenes...'
& $py "$r\tools\prepara_datos.py" $Juego $v; if ($LASTEXITCODE) { Falta 'no se pudieron preparar el sonido y las imagenes.' }
Copy-Item "$r\build\vita\shogun.vpk" "$Salida\shogun.vpk"
Write-Host "Listo: $Salida`n - Instala shogun.vpk con VitaShell.`n - Copia la carpeta 'shogunshowdown' de ux0_data dentro de ux0:data/ de la Vita."
