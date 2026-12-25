# Ejecuta en este PC las funciones de calculo del juego original y guarda entradas y resultados en hexadecimal.
param([string]$Managed = 'C:\Program Files (x86)\Steam\steamapps\common\Shogun Showdown\ShogunShowdown_Data\Managed', [string]$Lista = 'build/gen_prueba/pruebas.txt', [string]$Salida = 'work/casos.txt', [int]$Casos = 60)
Add-Type -TypeDefinition @'
using System; using System.IO; using System.Reflection; using System.Runtime.InteropServices; using System.Text; using System.Collections.Generic;
public static class Orig {
  static float[] F = {0f,1f,-1f,0.5f,0.25f,0.1f,0.9f,0.75f,2f,10f,-3.5f,0.333333f,100f,0.0001f,1e6f};
  static int[] I = {0,1,2,-1,3,5,10,7,100,-20};
  static object Valor(Type t, Random r, int caso) {
    if (t == typeof(float)) return caso % 3 != 0 ? (float)r.NextDouble() : F[r.Next(F.Length)];
    if (t == typeof(int)) return I[r.Next(I.Length)];
    if (t == typeof(bool)) return r.Next(2) == 1;
    if (t.IsEnum) { var v = Enum.GetValues(t); return v.GetValue(r.Next(v.Length)); }
    object o = Activator.CreateInstance(t);
    foreach (var f in t.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic)) f.SetValue(o, Valor(f.FieldType, r, caso));
    return o;
  }
  static void Hex(object o, StringBuilder s) {
    Type t = o.GetType();
    if (o is float f) s.AppendFormat("{0:x} ", BitConverter.SingleToUInt32Bits(f));
    else if (o is int i) s.AppendFormat("{0:x} ", i);
    else if (o is bool b) s.Append(b ? "1 " : "0 ");
    else if (t.IsEnum) s.AppendFormat("{0:x} ", Convert.ToInt32(o));
    else foreach (var c in t.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic)) Hex(c.GetValue(o), s);
  }
  public static string Corre(string dir, string lista, string salida, int casos) {
    AppDomain.CurrentDomain.AssemblyResolve += (x, e) => { var p = Path.Combine(dir, new AssemblyName(e.Name).Name + ".dll"); return File.Exists(p) ? Assembly.LoadFrom(p) : null; };
    var r = new Random(12345); int n = 0, ex = 0; var w = new StringBuilder(); var fallos = new Dictionary<string,int>();
    foreach (var l in File.ReadAllLines(lista)) {
      var q = l.Split(' '); var m = (MethodInfo)Assembly.LoadFrom(Path.Combine(dir, q[0] + ".dll")).ManifestModule.ResolveMethod(int.Parse(q[1]));
      for (int c = 0; c < casos; c++) {
        var ps = m.GetParameters(); var a = new object[ps.Length]; var s = new StringBuilder(q[0] + " " + q[1] + "|");
        for (int i = 0; i < a.Length; i++) { a[i] = Valor(ps[i].ParameterType, r, c); Hex(a[i], s); }
        s.Append("|");
        try { Hex(m.Invoke(null, a), s); }
        catch (TargetInvocationException e) { ex++; string k = q[2] + " " + e.InnerException.GetType().Name; fallos.TryGetValue(k, out int z); fallos[k] = z + 1; if (e.InnerException is TypeInitializationException || e.InnerException is System.Security.SecurityException) continue; s.Append("E"); }
        w.Append(s).Append('\n'); n++;
      }
    }
    File.WriteAllText(salida, w.ToString());
    return n + " casos, " + ex + " excepciones: " + string.Join("; ", fallos);
  }
}
'@
[Orig]::Corre($Managed, (Resolve-Path $Lista), (Join-Path (Get-Location) $Salida), $Casos)
