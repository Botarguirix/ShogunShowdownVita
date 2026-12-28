# Compila el ensayo propio (src/vm/pruebas_ensayo.cs) y guarda lo que da el .NET de este PC, para compararlo con la maquina de src/vm.
param([string]$Managed = 'C:\Program Files (x86)\Steam\steamapps\common\Shogun Showdown\ShogunShowdown_Data\Managed', [string]$Sal = 'build/vm')
$ErrorActionPreference = 'Stop'; New-Item -ItemType Directory -Force $Sal | Out-Null
Add-Type -Path "$PSHOME\Microsoft.CodeAnalysis.CSharp.dll" -ErrorAction SilentlyContinue
$opt = [Microsoft.CodeAnalysis.CSharp.CSharpCompilationOptions]::new([Microsoft.CodeAnalysis.OutputKind]::DynamicallyLinkedLibrary).WithOptimizationLevel('Release').WithAllowUnsafe($true)
$refs = 'mscorlib', 'System', 'System.Core' | ForEach-Object { [Microsoft.CodeAnalysis.MetadataReference]::CreateFromFile("$Managed\$_.dll") }
$t = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText([IO.File]::ReadAllText("$PSScriptRoot\..\src\vm\pruebas_ensayo.cs"))
$c = [Microsoft.CodeAnalysis.CSharp.CSharpCompilation]::Create('Ensayo', [Microsoft.CodeAnalysis.SyntaxTree[]]@($t), [Microsoft.CodeAnalysis.MetadataReference[]]$refs, $opt)
$dll = Join-Path (Resolve-Path $Sal) 'Ensayo.dll'; $fs = [IO.File]::Create($dll); $e = $c.Emit($fs); $fs.Close()
if (-not $e.Success) { $e.Diagnostics | Where-Object Severity -eq 'Error' | Select-Object -First 25 | ForEach-Object { "$_" }; exit 1 }
# en otro proceso, para no dejar la libreria abierta
pwsh -NoProfile -Command "Add-Type -Path '$dll'; `$l = foreach (`$q in 0..([Ensayo]::Casos - 1)) { foreach (`$n in 1, 2, 3, 6, 8, 13, 30) { `$r = try { [Ensayo]::Caso(`$q, `$n) } catch { 'E' }; (`$q, `$n, `$r) -join ' ' } }; [IO.File]::WriteAllLines('$((Resolve-Path $Sal).Path)\ensayo.txt', [string[]]`$l)"
"ensayo listo: $((Get-Content "$Sal/ensayo.txt").Count) resultados"
