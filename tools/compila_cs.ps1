# Compila los sustitutos propios (src/cs) contra las librerias del juego. Resultado en build/cs, que manda sobre Managed.
param([string]$Managed = 'C:\Program Files (x86)\Steam\steamapps\common\Shogun Showdown\ShogunShowdown_Data\Managed')
$ErrorActionPreference = 'Stop'; $r = Split-Path $PSScriptRoot
Add-Type -Path "$PSHOME\Microsoft.CodeAnalysis.CSharp.dll" -ErrorAction SilentlyContinue
$sal = "$r\build\cs"; New-Item -ItemType Directory -Force $sal | Out-Null
$opt = [Microsoft.CodeAnalysis.CSharp.CSharpCompilationOptions]::new([Microsoft.CodeAnalysis.OutputKind]::DynamicallyLinkedLibrary).WithOptimizationLevel('Release').WithAllowUnsafe($true).WithMetadataImportOptions('All')
# VitaPuente se compila con nombre de libreria hermana de Unity para ver sus miembros internos.
# Las piezas puente usan miembros internos de Unity: se pide al compilador que no compruebe la visibilidad.
$bf = $opt.GetType().GetProperty('TopLevelBinderFlags', [Reflection.BindingFlags]'NonPublic,Instance'); $bf.SetValue($opt, [Enum]::ToObject($bf.PropertyType, 1 -shl 22))
$refs = 'mscorlib', 'System', 'System.Core', 'netstandard', 'UnityEngine.CoreModule', 'UnityEngine.AnimationModule' | ForEach-Object { [Microsoft.CodeAnalysis.MetadataReference]::CreateFromFile("$Managed\$_.dll") }
$mal = 0
foreach ($x in @{ n = 'Unity.InputSystem'; f = 'Entrada.cs' }, @{ n = 'Unity.ResourceManager'; f = 'Espera.cs' }, @{ n = 'Unity.Localization'; f = 'Idiomas.cs'; r = 'Unity.ResourceManager' }, @{ n = 'Unity.RenderPipelines.Universal.Runtime'; f = 'Luces.cs' }, @{ n = 'Unity.RenderPipelines.Core.Runtime'; f = 'Efectos.cs' }, @{ n = 'VitaPuente'; f = 'Puente.cs'; como = 'UnityEngine.UIModule' }, @{ n = 'VitaJuego'; f = 'Juego.cs'; r = 'Unity.InputSystem', 'UnityEngine.UI', 'Unity.TextMeshPro'; juego = 'Assembly-CSharp' }, @{ n = 'VitaBot'; f = 'Bot.cs'; juego = 'Assembly-CSharp' }) {
    $t = [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText([IO.File]::ReadAllText("$r\src\cs\$($x.f)"))
    $rr = @($refs); foreach ($q in $x.r) { $de = if (Test-Path "$sal\$q.dll") { "$sal\$q.dll" } else { "$Managed\$q.dll" }; $rr += [Microsoft.CodeAnalysis.MetadataReference]::CreateFromFile($de) }
    if ($x.juego) { $rr += [Microsoft.CodeAnalysis.MetadataReference]::CreateFromFile("$Managed\$($x.juego).dll") }
    $c = [Microsoft.CodeAnalysis.CSharp.CSharpCompilation]::Create($(if ($x.como) { $x.como } else { $x.n }), [Microsoft.CodeAnalysis.SyntaxTree[]]@($t), [Microsoft.CodeAnalysis.MetadataReference[]]$rr, $opt)
    $fs = [IO.File]::Create("$sal\$($x.n).dll"); $e = $c.Emit($fs); $fs.Close()
    if (-not $e.Success) { $mal++; $e.Diagnostics | Where-Object Severity -eq 'Error' | Select-Object -First 25 | ForEach-Object { "$($x.f): $_" } }
}
if ($mal) { exit 1 } else { 'sustitutos listos' }
