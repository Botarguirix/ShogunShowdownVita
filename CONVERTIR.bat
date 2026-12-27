@echo off
rem Doble clic: prepara el VPK y los datos para la Vita desde tu copia de Steam (tools\convierte.ps1).
rem Si el juego esta en otra carpeta, arrastra la carpeta "Shogun Showdown" encima de este archivo.
cd /d "%~dp0"
where pwsh >nul 2>nul
if errorlevel 1 (
  echo Falta PowerShell 7. Instalalo desde https://aka.ms/powershell y vuelve a abrir este archivo.
  pause
  exit /b 1
)
if "%~1"=="" (
  pwsh -NoProfile -ExecutionPolicy Bypass -File tools\convierte.ps1
) else (
  pwsh -NoProfile -ExecutionPolicy Bypass -File tools\convierte.ps1 -Juego "%~1"
)
set R=%errorlevel%
echo.
pause
exit /b %R%
