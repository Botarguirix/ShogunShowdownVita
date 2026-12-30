// Ensayo propio de la maquina: cada caso devuelve un numero que debe salir igual en .NET y en src/vm. No contiene nada del juego.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;

public static class Ensayo {
    interface IForma { int Area(int k); int Nombre { get; } }
    struct Caja : IForma, IEquatable<Caja>, IComparable<Caja> { public byte a; public short b; public long c; public int Area(int k) { a++; return a * k + b; } public int Nombre { get { return (int)c; } } public bool Equals(Caja o) { return c == o.c; } public override int GetHashCode() { return (int)c * 7; } public int CompareTo(Caja o) { return c.CompareTo(o.c); } }
    class Base : IForma { protected int x = 3; public virtual int Area(int k) { return x * k; } public virtual int Nombre { get { return 11; } } public int Fijo() { return Area(2) + Nombre; } }
    class Hija : Base { new int x = 5; public override int Area(int k) { return base.Area(k) + x; } }
    sealed class Nieta : Hija { public override int Nombre { get { return 13; } } }
    enum Tono : byte { Rojo = 1, Verde = 200, Azul }
    delegate int Aviso(int a, ref int b);
    static int cuenta; static readonly int[] tabla = { 3, 1, 4, 1, 5, 9, 2, 6 }; static readonly long[] largos = { 1L << 40, -5, 7 }; static readonly double[] dec = { 1.5, -2.25 };
    class Fallo : Exception { public int n; public Fallo(int q) : base("x") { n = q; } }
    static int Mas(int a, ref int b) { b += a; return b; }
    static int Muchos(byte a, sbyte b, short c, ushort d, char e, long f, float g, double h, Caja i, bool j) { return a + b + c + d + e + (int)f + (int)g + (int)h + i.b + (j ? 1 : 0); }
    static T Mayor<T>(T a, T b) where T : IComparable<T> { return a.CompareTo(b) > 0 ? a : b; }
    static int AreaDe<T>(ref T x, int k) where T : IForma { return x.Area(k); }
    static IEnumerable<int> Serie(int n) { try { for (int i = 0; i < n; i++) { if (i == 5) yield break; yield return i * i; } } finally { cuenta += 100; } }
    static int Prof(int n) { try { if (n == 0) throw new Fallo(7); return Prof(n - 1) + 1; } finally { cuenta++; } }
    static int Bucle() { int r = 0; for (int i = 0; i < 6; i++) { try { if (i == 1) continue; if (i == 4) break; try { if (i == 3) throw new InvalidOperationException(); r += 10; } catch (InvalidOperationException) { r += 1000; continue; } finally { r += 1; } } finally { r += 100; } } return r; }
    static int Relanza() { int r = 1; try { try { object o = null; o.ToString(); } catch (NullReferenceException) { r = r * 3 + 1; throw; } finally { r *= 5; } } catch (Exception e) { r += e is NullReferenceException ? 1000 : 1; } return r; }
    static int Que(Func<int> f) { try { return f(); } catch (DivideByZeroException) { return -1; } catch (NullReferenceException) { return -7; } catch (IndexOutOfRangeException) { return -2; } catch (InvalidCastException) { return -3; } catch (OverflowException) { return -4; } catch (KeyNotFoundException) { return -5; } catch (ArgumentException) { return -6; } catch (Fallo e) { return -100 - e.n; } catch (Exception) { return -8; } }
    static long Mezcla(long h, long v) { return h * 1000003 ^ v; }

    public const int Casos = 43;
    public static long Caso(int q, int n) {
        long h = q * 31 + 7; cuenta = 0;
        switch (q) {
            case 0: for (int i = 0; i < 200; i++) { h = Mezcla(h, i * n / (i % 7 + 1)); h ^= h >> 3; h += (int)((uint)(i * -77 * n) >> 5); } return h;
            case 1: { uint u = (uint)n * 2654435761u; ulong w = u * 0x9E3779B97F4A7C15ul; return (long)(w / 7 + w % 1000003) ^ (long)(u / 3u) ^ (w > 5ul ? 1 : 0) ^ (u < 0x80000000u ? 2 : 0); }
            case 2: { long x = (long)n * -123456789L; return (x / 1000) ^ (x % 77) ^ (x << 5) ^ (x >> 9) ^ (long)((ulong)x >> 9) ^ ~x ^ -x; }
            case 3: { sbyte a = (sbyte)(n * 37); byte b = (byte)(n * 91); short c = (short)(n * 7777); ushort d = (ushort)(n * -3333); char e = (char)(65 + n % 20); a += 100; b += 200; c -= 30000; d++; return Muchos(b, a, c, d, e, n, n * 1.5f, n * -2.5, new Caja { b = 9 }, n > 3); }
            case 4: { double x = n * 1.37 - 20; float f = (float)x * 3.3f; return (long)(x * 1e6) ^ (int)f ^ (long)Math.Sqrt(n * 1000) ^ BitConverter.DoubleToInt64Bits(x % 3.1) ^ (f > x ? 1 : 0) ^ (double.IsNaN(x / 0 * 0) ? 4 : 0) ^ (uint)Math.Abs(x); }
            case 5: { var l = new List<int>(); for (int i = 0; i < n + 5; i++) l.Add((i * 7919) % 101); l.Sort(); l.RemoveAt(1); l.Insert(2, 55); l.Reverse(); foreach (int x in l) h = Mezcla(h, x); return h + l.IndexOf(55) + l.Count; }
            case 6: { var d = new Dictionary<string, int>(); for (int i = 0; i < n + 9; i++) d["k" + (char)(65 + i % 26)] = i; int z; if (d.TryGetValue("kC", out z)) h += z; d.Remove("kA"); foreach (var p in d) h = Mezcla(h, p.Key.Length * p.Value); return h + d.Count; }
            case 7: { var b = new StringBuilder(); for (int i = 0; i < n; i++) { b.Append((char)(97 + i % 26)); b.Append("--"); } string s = b.ToString().ToUpperInvariant().Replace("--", "+").Substring(n / 2); foreach (char c in s) h = Mezcla(h, c); return h + s.IndexOf('+') + string.Join(",", s.Split('+')).Length; }
            case 8: { IForma[] f = { new Base(), new Hija(), new Nieta(), new Caja { a = 2, b = 3, c = 17 } }; foreach (var x in f) { h = Mezcla(h, x.Area(n)); h = Mezcla(h, x.Nombre); h += x.Area(1); } return h + ((Base)f[2]).Fijo(); }
            case 9: { var c = new Caja { a = 250, b = -4, c = n }; int s = 0; for (int i = 0; i < 9; i++) s += AreaDe(ref c, i); object o = c; ((IForma)o).Area(1); s += ((Caja)o).a * 3 + c.a; return s; }
            case 10: { Aviso a = Mas; a += (int x, ref int y) => { y *= 2; return y + n; }; a += Mas; int t = 5; int r = a(3, ref t); a -= Mas; r = r * 100 + a(1, ref t); return r * 1000L + t; }
            case 11: return Bucle();
            case 12: return Relanza();
            case 13: { try { Prof(n % 20); } catch (Fallo e) { h += e.n * 100; } return h + cuenta; }
            case 14: { foreach (int x in Serie(n)) h = Mezcla(h, x); h += cuenta; foreach (int x in Serie(9)) if (x > 3) break; return h * 3 + cuenta; }
            case 15: { int z = n - n; return Que(() => n / z) * 10 + Que(() => tabla[n + 8]) * 100 + Que(() => { object o = "a"; return (int)o; }) * 1000 + Que(() => checked(int.MaxValue + n + 1)) * 10000 + Que(() => new Dictionary<int, int>()[n]) * 100000 + Que(() => { throw new Fallo(n); }); }
            case 16: return tabla.Where(x => x > 1).Select(x => x * n).OrderByDescending(x => x).Skip(1).Take(4).Aggregate(h, (a, b) => Mezcla(a, b)) + tabla.Sum() + tabla.Max() + tabla.Distinct().Count() + (tabla.Any(x => x == 9) ? 5 : 0);
            case 17: { var m = new int[4, 5]; for (int i = 0; i < 4; i++) for (int j = 0; j < 5; j++) m[i, j] = i * j + n; m[2, 3] += 7; int s = 0; foreach (int x in m) s = s * 3 + x; return s + m.GetLength(1) + m.Length; }
            case 18: { int? a = n > 10 ? n : (int?)null; long? b = 5; object o = a; h += o == null ? 1 : (int)o; h += a.GetValueOrDefault(9) * 3 + (a.HasValue ? 1 : 0); long? c = a + b; return h + (c ?? -7) + (((int?)o) ?? 77); }
            case 19: { Tono t = (Tono)(n * 40); object o = Tono.Verde; h += (int)t; h += o.Equals(Tono.Verde) ? 10 : 0; h += (Tono)o == Tono.Azul ? 100 : 0; var d = new Dictionary<Tono, int> { { Tono.Rojo, 4 }, { Tono.Azul, 9 } }; h += d[Tono.Azul]; switch (t) { case Tono.Rojo: h++; break; case Tono.Verde: h += 50; break; } return h; }
            case 20: { var s = new HashSet<Caja>(); for (int i = 0; i < 30; i++) s.Add(new Caja { c = i % (n % 9 + 2) }); var l = s.ToList(); l.Sort(); l.Reverse(); foreach (var x in l) h = Mezcla(h, x.c); return h + Mayor(new Caja { c = 3 }, new Caja { c = n }).c + Mayor("ab", "b").Length + Mayor(n, 9); }
            case 21: { var c = new Queue<int>(); var p = new Stack<int>(); for (int i = 0; i < n; i++) { c.Enqueue(i); p.Push(i * 2); if (i % 3 == 0) { h += c.Dequeue(); h ^= p.Pop(); } } foreach (int x in c) h = Mezcla(h, x); foreach (int x in p) h = Mezcla(h, x); return h; }
            case 22: { long s = 0; foreach (long x in largos) s ^= x * n; foreach (double x in dec) s += (long)(x * 4 * n); int[] t = (int[])tabla.Clone(); Array.Sort(t); Array.Reverse(t, 1, 4); foreach (int x in t) s = Mezcla(s, x); return s + Array.IndexOf(tabla, 5); }
            case 23: { var v = new Caja[6]; for (int i = 0; i < 6; i++) { v[i].c = i * n; v[i].b = (short)-i; v[i].a = (byte)(i * 60); } var w = v[3]; w.c = 99; v[4] = w; ref Caja r = ref v[5]; r.c += 1000; foreach (var x in v) h = Mezcla(h, x.c + x.b * 7 + x.a); return h; }
            case 24: { object[] o = { 1, "dos", 3.5, null, 'c', 7L, new Hija(), Tono.Azul, new int[2] }; foreach (object x in o) { h *= 5; if (x is int) h += (int)x; else if (x is string) h += ((string)x)[1]; else if (x is double) h += (long)((double)x * 2); else if (x is Base) h += (x as IForma).Area(2); else if (x is Array) h += ((Array)x).Length + 40; else if (x is Tono) h += (byte)(Tono)x; else if (x == null) h += 77; } return h; }
            case 25: { unchecked { int a = int.MinValue; long b = long.MinValue; return (a - n) ^ (int)(b >> n) ^ (long)(uint)a ^ (a >> 31) ^ (int)((uint)a >> 31) ^ (b + a) ^ (sbyte)(n * 99) ^ (long)(float)b ^ (ushort)(-n); } }
            case 26: { string a = "Mañana", b = "manana"; h += a.Length + (a == b ? 1 : 0) + (a.Equals("Mañana") ? 2 : 0) + a.IndexOf("ana") * 10 + (a.StartsWith("Ma", StringComparison.Ordinal) ? 100 : 0) + string.CompareOrdinal(a, b); h += a.Trim('M').PadLeft(9, '*').ToCharArray()[3]; return h + (string.IsNullOrEmpty("") ? 3 : 0) + string.Concat(a, b, "z").LastIndexOf('a'); }
            case 27: { var a = new List<Func<int, int>>(); for (int i = 0; i < 5; i++) { int j = i; a.Add(x => x * j + i); } foreach (var f in a) h = Mezcla(h, f(n)); return h; }
            case 28: { var g = Enumerable.Range(1, n + 3).GroupBy(x => x % 3).ToDictionary(x => x.Key, x => x.Sum()); foreach (var k in g.Keys.OrderBy(x => x)) h = Mezcla(h, g[k]); return h + Enumerable.Range(0, 5).Zip(tabla, (x, y) => x * y).Last() + Enumerable.Reverse(tabla).First(); }
            case 29: { int r = 0; for (int i = 0; i < 3; i++) for (int j = 0; ; j++) { try { try { if (j == i) break; r += 3; } finally { r = r * 2 + 1; if (r > 1000) r -= 900; } } catch (Exception) { r = -1; } } return r; }
            case 30: { var l = new LinkedList<int>(); for (int i = 0; i < n; i++) if (i % 2 == 0) l.AddLast(i); else l.AddFirst(i); foreach (int x in l) h = Mezcla(h, x); var s = new SortedDictionary<int, int>(); foreach (int x in tabla) s[x * n % 11] = x; foreach (var p in s) h = Mezcla(h, p.Key * 20 + p.Value); return h; }
            case 31: { Tuple<int, string> t = Tuple.Create(n, "a"); var v = (a: n, b: 2.5f, c: "q"); v.a++; var w = v; w.c = "zz"; return t.Item1 * 100 + v.a + (int)(w.b * 4) + v.c.Length + w.c.Length * 10 + (v.Equals(w) ? 1 : 0); }
            case 32: { int[][] j = new int[n % 5 + 1][]; for (int i = 0; i < j.Length; i++) { j[i] = new int[i + 1]; for (int k = 0; k <= i; k++) j[i][k] = i ^ k; } foreach (var a in j) foreach (int x in a) h = Mezcla(h, x); return h; }
            case 33: { decimal m = 0; m = n; m = m * 12.5m - 3; if (m > 20m) m++; return (long)m; }
            case 34: { float a = n * 0.1f, b = float.NaN; int r = 0; if (a < b) r |= 1; if (!(a < b)) r |= 2; if (a >= b) r |= 4; if (!(a >= b)) r |= 8; if (b != b) r |= 16; if (a == 0.3f) r |= 32; r |= a > 1 ? 64 : 0; r |= a <= 1 ? 128 : 0; return r; }
            case 35: { var r = new System.Random(n); for (int i = 0; i < 20; i++) h = Mezcla(h, r.Next(1000)); return h ^ (long)(r.NextDouble() * 1e6); }
            case 36: { var l = tabla.ToList(); int s = 0; try { foreach (int x in l) { s += x; if (x == 4) l.Add(1); } } catch (InvalidOperationException) { s += 1000; } l.RemoveAll(x => x == 1); return s * 10 + l.Count + l.FindIndex(x => x == 9) + (l.Contains(6) ? 100 : 0) + l.BinarySearch(3); }
            case 37: { Type a = typeof(Hija), b = new Nieta().GetType(); return (a == b ? 1 : 0) + (a.IsAssignableFrom(b) ? 2 : 0) + (b.IsAssignableFrom(a) ? 4 : 0) + b.Name.Length * 10 + (typeof(List<int>) == typeof(List<string>) ? 100 : 0) + (typeof(IEnumerable<object>).IsAssignableFrom(typeof(List<string>)) ? 1000 : 0); }
            case 38: { unsafe { int* p = stackalloc int[10]; for (int i = 0; i < 10; i++) p[i] = i * n; int s = 0; for (int* z = p; z < p + 10; z++) s = s * 3 + *z; fixed (int* t = tabla) s += t[4]; return s + sizeof(Caja); } }
            case 39: { var d = new Dictionary<int, long>(); for (int i = 0; i < n * 7; i++) d[i * 7919 - 20000] = i; for (int i = 0; i < n * 7; i += 3) d.Remove(i * 7919 - 20000); for (int i = 0; i < n * 5; i++) d[-i] = i * 3; int r = Que(() => { d.Add(-1, 4); return 1; }); d[-1] += 5; int k = 0; foreach (var p in d) { h = Mezcla(h, p.Key); h = Mezcla(h, p.Value); if (++k > 60) break; } long z; return Mezcla(h, d.Count * 10 + r + (d.TryGetValue(int.MinValue, out z) ? 1 : 0) + (d.ContainsKey(-20000) ? 2 : 0)); }
            case 40: { var d = new Dictionary<uint, Caja3>(); for (uint i = 0; i < n * 20; i++) { uint c = i * 2654435761u; if (!d.ContainsKey(c)) d.Add(c, new Caja3 { a = i, b = (byte)i, c = i * 0.5 }); } d.Clear(); for (uint i = 0; i < n + 3; i++) d[i ^ 0x80000000u] = new Caja3 { a = i, c = 2 }; foreach (var p in d) h = Mezcla(h, p.Key + p.Value.a + (long)p.Value.c + p.Value.b); Dictionary<int, int> nada = null; var v = new Dictionary<int, int>(new Pares()); v[2] = 1; v[4] = 7; v[3] = 9; return Mezcla(h, v.Count * 100 + v[8] + Que(() => nada[1]) * 10 + Que(() => new Dictionary<uint, int>()[3u]) * 1000); }
            case 41: { string a = new string('q', n), b = new string('q', n), c = b + "z", e = null; h = (a == b ? 1 : 0) + (a == c ? 2 : 0) + (a != e ? 4 : 0) + (string.Equals(e, null) ? 8 : 0) + (c.Equals((object)(a + "z")) ? 16 : 0) + ("".Equals(a.Substring(n)) ? 32 : 0); for (int i = 0; i < n + 4; i++) { int x = i; h = Mezcla(h, Chica(ref x, i) + Suma2(x, Mayor(i, 5)) + Que(() => Nada(i > 3 ? null : a))); } return h; }
            default: { string[] v = { "uno", "dos", "tres", "cuatro" }; Array.Sort(v, (a, b) => a.Length != b.Length ? a.Length - b.Length : string.CompareOrdinal(a, b)); foreach (string s in v) h = Mezcla(h, s[0]); return h; }
        }
    }
    struct Caja3 { public uint a; public byte b; public double c; }
    class Pares : IEqualityComparer<int> { public bool Equals(int a, int b) => a % 2 == b % 2; public int GetHashCode(int a) => a % 2; }
    static int Chica(ref int x, int i) { int nuevo; if (i % 2 == 0) { x += 3; return x; } nuevo = x; x = -nuevo; return nuevo; }   // pequenas: se copian dentro de quien las llama
    static int Suma2(int a, int b) { int t = 0; t += a; t += b; return t; }
    static int Mayor(int a, int b) => a > b ? a : b;
    static int Nada(string s) => s.Length;
    public static long Carga(int n) { long h = 1; var v = new int[64]; for (int i = 0; i < n; i++) { v[i & 63] += i ^ (int)h; h = h * 31 + v[(i * 7) & 63]; if ((h & 1) == 0) h++; } return h; }
}
