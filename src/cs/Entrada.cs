// Sustituto propio y pequeno de Unity.InputSystem: solo lo que el juego usa, leyendo el mando de la Vita.
// Los campos guardados conservan nombre y orden para leer los datos originales del juego.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Text;
using UnityEngine.Events;
using UnityEngine.InputSystem.Controls;
using UnityEngine.InputSystem.Utilities;

namespace UnityEngine.InputSystem.Utilities {
    public struct ReadOnlyArray<T> : IReadOnlyList<T> {
        internal T[] a; internal int ini, n;
        public ReadOnlyArray(T[] v) { a = v; ini = 0; n = v == null ? 0 : v.Length; }
        public ReadOnlyArray(T[] v, int i, int c) { a = v; ini = i; n = c; }
        public int Count => n;
        public T this[int i] { get { if (i < 0 || i >= n) throw new ArgumentOutOfRangeException("index"); return a[ini + i]; } }
        public int IndexOf(Predicate<T> p) { for (int i = 0; i < n; i++) if (p(a[ini + i])) return i; return -1; }
        public Enumerator GetEnumerator() => new Enumerator { a = a, i = ini - 1, fin = ini + n };
        IEnumerator<T> IEnumerable<T>.GetEnumerator() => GetEnumerator();
        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
        public struct Enumerator : IEnumerator<T> {
            internal T[] a; internal int i, fin;
            public bool MoveNext() => ++i < fin;
            public T Current => a[i];
            object IEnumerator.Current => a[i];
            public void Reset() { throw new NotSupportedException(); }
            public void Dispose() { }
        }
    }
}

namespace UnityEngine.InputSystem.Controls {
    public class AxisControl : InputControl<float> { internal AxisControl(string n, InputDevice d) : base(n, d) { } public override float ReadValue() => valor; }
    public class ButtonControl : AxisControl { internal ButtonControl(string n, InputDevice d) : base(n, d) { } public bool isPressed => valor >= InputSystem.Umbral; }
    public class Vector2Control : InputControl<Vector2> {
        public AxisControl x { get; } public AxisControl y { get; }
        internal Vector2Control(string n, InputDevice d) : base(n, d) { x = new AxisControl(n + "/x", d); y = new AxisControl(n + "/y", d); }
        public override Vector2 ReadValue() => new Vector2(x.valor, y.valor);
        internal override float Magnitud => ReadValue().magnitude;
    }
    public class StickControl : Vector2Control { internal StickControl(string n, InputDevice d) : base(n, d) { } }
}

namespace UnityEngine.InputSystem {
    public enum InputDeviceChange { Added, Removed, Disconnected, Reconnected, Enabled, Disabled, UsageChanged, ConfigurationChanged, SoftReset, HardReset, Destroyed }
    public enum InputActionChange { ActionEnabled, ActionDisabled, ActionMapEnabled, ActionMapDisabled, ActionStarted, ActionPerformed, ActionCanceled, BoundControlsAboutToChange, BoundControlsChanged }
    public enum InputActionType { Value, Button, PassThrough }
    public enum PlayerNotifications { SendMessages, BroadcastMessages, InvokeUnityEvents, InvokeCSharpEvents }
    public interface IInputActionCollection2 : IEnumerable<InputAction> { }

    public abstract class InputControl {
        internal float valor; internal string nombre; internal InputDevice disp;
        internal InputControl(string n, InputDevice d) { nombre = n; disp = d; }
        public string name => nombre;
        public InputDevice device => disp;
        public string path => disp == this ? "/" + nombre : "/" + disp.nombre + "/" + nombre;
        public bool synthetic => nombre.IndexOf('/') >= 0;   // direcciones calculadas a partir de una palanca o cruceta
        internal virtual float Magnitud => valor < 0 ? -valor : valor;
        internal virtual object Caja => valor;
    }
    public abstract class InputControl<T> : InputControl where T : struct {
        internal InputControl(string n, InputDevice d) : base(n, d) { }
        public abstract T ReadValue();
        internal override object Caja => ReadValue();
    }
    public static class InputControlExtensions { public static bool IsPressed(this InputControl c, float p = 0) => c.Magnitud >= (p > 0 ? p : InputSystem.Umbral); }
    public class InputDevice : InputControl {
        internal InputControl[] controles = new InputControl[0];
        internal InputDevice(string n) : base(n, null) { disp = this; }
        public ReadOnlyArray<InputControl> allControls => new ReadOnlyArray<InputControl>(controles);
        internal InputControl Busca(string n) { foreach (var c in controles) if (c.nombre == n) return c; return null; }
    }
    public class Pointer : InputDevice { public Vector2Control position { get; } internal Pointer(string n) : base(n) { position = new Vector2Control("position", this); } }
    public class Mouse : Pointer { public static Mouse current { get; internal set; } internal Mouse() : base("Mouse") { } }
    public class Keyboard : InputDevice { public static Keyboard current { get; internal set; } internal Keyboard() : base("Keyboard") { } }
    public class Gamepad : InputDevice {
        public static Gamepad current { get; internal set; }
        public StickControl leftStick { get; }
        // El orden es el mismo que da VitaMando.Lee.
        internal static readonly string[] Nombres = {
            "buttonSouth", "buttonEast", "buttonWest", "buttonNorth", "dpad/up", "dpad/down", "dpad/left", "dpad/right", "leftShoulder", "rightShoulder",
            "leftTrigger", "rightTrigger", "start", "select", "leftStickPress", "rightStickPress",
            "leftStick/up", "leftStick/down", "leftStick/left", "leftStick/right", "rightStick/up", "rightStick/down", "rightStick/left", "rightStick/right" };
        internal Gamepad() : base("Gamepad") {
            leftStick = new StickControl("leftStick", this);
            controles = new InputControl[Nombres.Length + 1];
            for (int i = 0; i < Nombres.Length; i++) controles[i] = new ButtonControl(Nombres[i], this);
            controles[Nombres.Length] = leftStick;
        }
        internal void Lee() {
            for (int i = 0; i < Nombres.Length; i++) controles[i].valor = VitaMando.Lee(i);
            // La Vita no tiene L2/R2 ni palancas que se pulsen. Informacion: tocar la pantalla y, sin tactil, palanca derecha arriba (o L+R en el clasico).
            float l = VitaMando.Lee(24), r = VitaMando.Lee(25), toque = Math.Max(VitaMando.Lee(26), VitaMando.Lee(27));
            if (InputSystem.jugadores.Count > 0 && InputSystem.jugadores[0].currentControlScheme == "GamepadLegacy") {
                Suma(8, l); Suma(9, r); Suma(15, Math.Max(toque, Math.Min(l, r)));
                // Coger ficha iba en el gatillo derecho: pasa a triangulo. Girarse sigue en cruceta y palanca arriba.
                Suma(11, controles[3].valor); controles[3].valor = 0;
            } else {
                Suma(10, l); Suma(11, r);
                palanca = controles[20].valor >= (palanca ? 0.4f : 0.7f);   // se enciende y apaga con un gesto claro, sin rebotes
                Suma(9, Math.Max(toque, palanca ? 1 : 0));
                controles[15].valor = 0;   // en estos repartos es una funcion de pruebas del juego
            }
            leftStick.x.valor = controles[19].valor - controles[18].valor;
            leftStick.y.valor = controles[16].valor - controles[17].valor;
        }
        bool palanca;
        void Suma(int i, float v) { if (v > controles[i].valor) controles[i].valor = v; }
        public void SetMotorSpeeds(float a, float b) { }   // la Vita no vibra
    }
    static class VitaMando { [MethodImpl(MethodImplOptions.InternalCall)] internal static extern float Lee(int control); }

    public static class InputSystem {
        internal const float Umbral = 0.5f;
        internal static readonly List<PlayerInput> jugadores = new List<PlayerInput>();
        internal static InputActionRebindingExtensions.RebindingOperation cambio;
        internal static bool esperaSoltar;
        public static event Action<object, InputActionChange> onActionChange;
        public static event Action<InputDevice, InputDeviceChange> onDeviceChange;
        internal static void Avisa(object o, InputActionChange c) => onActionChange?.Invoke(o, c);
        // Lo llama el motor al principio de cada cuadro.
        static void Actualiza() {
            if (Gamepad.current == null) { Gamepad.current = new Gamepad(); onDeviceChange?.Invoke(Gamepad.current, InputDeviceChange.Added); }
            Gamepad.current.Lee();
            if (cambio != null) { cambio.Mira(); return; }
            if (esperaSoltar) {   // el boton que acaba un cambio de tecla no debe hacer nada mas en el menu
                foreach (var x in Gamepad.current.controles) if (x is ButtonControl && x.Magnitud >= Umbral) return;
                esperaSoltar = false;
            }
            foreach (var j in jugadores.ToArray()) j.Procesa();
        }
    }

    [Serializable] public struct InputBinding {
        [Flags] public enum DisplayStringOptions { DontUseShortDisplayNames = 1, DontOmitDevice = 2, DontIncludeInteractions = 4, IgnoreBindingOverrides = 8 }
        [Flags] internal enum Flags { None = 0, Composite = 4, PartOfComposite = 8 }
        [SerializeField] string m_Name; [SerializeField] internal string m_Id; [SerializeField] string m_Path; [SerializeField] string m_Interactions; [SerializeField] string m_Processors;
        [SerializeField] internal string m_Groups; [SerializeField] string m_Action; [SerializeField] internal Flags m_Flags;
        [NonSerialized] internal string m_OverridePath;
        [NonSerialized] string rutaVista, grupoVisto; [NonSerialized] InputControl ctlVisto; [NonSerialized] bool deGrupo, conGrupo, mirada;
        // El control de este enlace, o nada si es de otro grupo. Solo se busca cuando cambia algo.
        internal InputControl Resuelve(string grupo) {
            if (!conGrupo || (object)grupoVisto != (object)grupo) { conGrupo = true; grupoVisto = grupo; deGrupo = InputAction.EnGrupo(m_Groups, grupo); }
            if (!deGrupo) return null;
            if (!mirada || (object)rutaVista != (object)effectivePath) { rutaVista = effectivePath; ctlVisto = InputAction.Control(rutaVista); mirada = true; }
            return ctlVisto;
        }
        public string name => m_Name; public string path => m_Path; public string overridePath { get => m_OverridePath; set => m_OverridePath = value; }
        public string effectivePath => m_OverridePath ?? m_Path; public string groups => m_Groups; public string action => m_Action;
        public Guid id => new Guid(m_Id);
        public bool isComposite => (m_Flags & Flags.Composite) != 0; public bool isPartOfComposite => (m_Flags & Flags.PartOfComposite) != 0;
    }

    [Serializable] public struct InputControlScheme {
        [Serializable] public struct DeviceRequirement { [Flags] internal enum Flags { None = 0 } [SerializeField] internal string m_ControlPath; [SerializeField] internal Flags m_Flags; }
        [SerializeField] internal string m_Name; [SerializeField] internal string m_BindingGroup; [SerializeField] internal DeviceRequirement[] m_DeviceRequirements;
    }

    [Serializable] public class InputAction {
        [Flags] internal enum ActionFlags { None = 0 }
        [SerializeField] string m_Name; [SerializeField] InputActionType m_Type; [SerializeField] string m_ExpectedControlType; [SerializeField] internal string m_Id;
        [SerializeField] string m_Processors; [SerializeField] string m_Interactions; [SerializeField] InputBinding[] m_SingletonActionBindings; [SerializeField] ActionFlags m_Flags;
        [NonSerialized] internal InputActionMap mapa; [NonSerialized] internal InputBinding[] enlaces;
        [NonSerialized] internal bool activa, espera; [NonSerialized] internal InputControl ultimo; [NonSerialized] internal object valor;
        public event Action<CallbackContext> started, performed, canceled;
        public string name => m_Name; public InputActionType type => m_Type; public InputActionMap actionMap => mapa;
        public ReadOnlyArray<InputBinding> bindings => new ReadOnlyArray<InputBinding>(enlaces);

        public struct CallbackContext {
            internal InputAction accion; internal int fase; internal InputControl ctl; internal object val;   // fase: 0 empieza, 1 hecha, 2 soltada
            public InputAction action => accion;
            public bool started => fase == 0; public bool performed => fase == 1; public bool canceled => fase == 2;
            public InputControl control => ctl;
            public T ReadValue<T>() where T : struct => val is T v ? v : default(T);
        }

        internal static bool EnGrupo(string grupos, string g) {
            if (g == null || string.IsNullOrEmpty(grupos)) return true;
            for (int i = 0; i < grupos.Length; i++) {   // sin crear textos: se llama muchas veces por cuadro
                int j = 0;
                while (i < grupos.Length && grupos[i] != ';') { if (j >= 0) j = j < g.Length && grupos[i] == g[j] ? j + 1 : -1; i++; }
                if (j == g.Length) return true;
            }
            return false;
        }
        internal static InputControl Control(string ruta) {
            if (ruta == null || Gamepad.current == null || !ruta.StartsWith("<Gamepad>/")) return null;
            return Gamepad.current.Busca(ruta.Substring(10));
        }
        // El enlace mas pulsado manda, como en el original.
        InputControl Mejor(string grupo, out object v) {
            InputControl r = null; float m = 0; v = null;
            for (int i = 0; i < enlaces.Length; i++) {
                if (enlaces[i].isComposite) {
                    Vector2 d = Vector2.zero; float eje = 0; InputControl c1 = null; bool es2 = enlaces[i].path[0] != '1';
                    for (int j = i + 1; j < enlaces.Length && enlaces[j].isPartOfComposite; j++) {
                        i = j;
                        var p = enlaces[j].Resuelve(grupo);
                        if (p == null || p.Magnitud < InputSystem.Umbral) continue;
                        c1 = p;
                        switch (enlaces[j].name.ToLowerInvariant()) { case "up": d.y += 1; break; case "down": d.y -= 1; break; case "left": d.x -= 1; break; case "right": d.x += 1; break; case "positive": eje += 1; break; case "negative": eje -= 1; break; }
                    }
                    float mc = es2 ? d.magnitude : eje < 0 ? -eje : eje;
                    if (c1 != null && mc > m) { m = mc; r = c1; if (es2) v = d.normalized; else v = eje; }
                    continue;
                }
                if (enlaces[i].isPartOfComposite) continue;
                var c = enlaces[i].Resuelve(grupo);
                if (c != null && c.Magnitud > m) { m = c.Magnitud; r = c; v = c.Caja; }
            }
            if (r != null && m_Type == InputActionType.Button && m < InputSystem.Umbral) r = null;
            return r;
        }
        void Manda(int fase, PlayerInput j) {
            var x = new CallbackContext { accion = this, fase = fase, ctl = ultimo, val = valor };
            (fase == 0 ? started : fase == 1 ? performed : canceled)?.Invoke(x);
            j.Manda(this, x);
        }
        internal void Procesa(string grupo, PlayerInput j) {
            object v; var c = Mejor(grupo, out v);
            if (espera) { if (c == null) espera = false; return; }
            if (c != null && !activa) { activa = true; ultimo = c; valor = v; Manda(0, j); Manda(1, j); }
            else if (c != null && m_Type != InputActionType.Button && !Equals(v, valor)) { ultimo = c; valor = v; Manda(1, j); }
            else if (c == null && activa) { activa = false; valor = null; Manda(2, j); }
        }
        internal void Apaga(PlayerInput j) { if (activa) { activa = false; valor = null; Manda(2, j); } espera = true; }
    }

    [Serializable] public class InputActionMap : IInputActionCollection2 {
        [SerializeField] string m_Name; [SerializeField] internal string m_Id; [SerializeField] internal InputActionAsset m_Asset;
        [SerializeField] internal InputAction[] m_Actions; [SerializeField] internal InputBinding[] m_Bindings;
        public string name => m_Name; public InputActionAsset asset => m_Asset;
        internal void Prepara(InputActionAsset a) {
            m_Asset = a;
            foreach (var x in m_Actions) {
                x.mapa = this;
                var l = new List<InputBinding>();
                foreach (var b in m_Bindings) if (b.action == x.name || b.action == x.m_Id) l.Add(b);
                x.enlaces = l.ToArray();
            }
        }
        public IEnumerator<InputAction> GetEnumerator() => ((IEnumerable<InputAction>)m_Actions).GetEnumerator();
        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    public class InputActionAsset : ScriptableObject, IInputActionCollection2 {
        [SerializeField] internal InputActionMap[] m_ActionMaps; [SerializeField] internal InputControlScheme[] m_ControlSchemes;
        [NonSerialized] bool listo;
        internal InputActionMap[] Mapas { get { if (!listo) { listo = true; foreach (var m in m_ActionMaps) m.Prepara(this); } return m_ActionMaps; } }
        public InputActionMap FindActionMap(string n, bool falla = false) {
            foreach (var m in Mapas) if (string.Equals(m.name, n, StringComparison.OrdinalIgnoreCase) || m.m_Id == n) return m;
            if (falla) throw new ArgumentException("No hay mapa " + n);
            return null;
        }
        public InputAction FindAction(string n, bool falla = false) {
            int p = n.IndexOf('/');
            foreach (var m in Mapas) {
                if (p >= 0 && !string.Equals(m.name, n.Substring(0, p), StringComparison.OrdinalIgnoreCase)) continue;
                string q = p >= 0 ? n.Substring(p + 1) : n;
                foreach (var a in m.m_Actions) if (string.Equals(a.name, q, StringComparison.OrdinalIgnoreCase) || a.m_Id == n) return a;
            }
            if (falla) throw new ArgumentException("No hay accion " + n);
            return null;
        }
        public InputAction this[string n] => FindAction(n) ?? throw new KeyNotFoundException(n);
        internal string Grupo(string esquema) { if (esquema != null) foreach (var s in m_ControlSchemes) if (s.m_Name == esquema) return s.m_BindingGroup; return null; }
        public IEnumerator<InputAction> GetEnumerator() { foreach (var m in Mapas) foreach (var a in m.m_Actions) yield return a; }
        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    public class InputActionReference : ScriptableObject {
        [SerializeField] InputActionAsset m_Asset; [SerializeField] string m_ActionId;
        public InputAction action => m_Asset == null ? null : m_Asset.FindAction(m_ActionId);
    }

    public class PlayerInput : MonoBehaviour {
        [Serializable] public class ActionEvent : UnityEvent<InputAction.CallbackContext> { [SerializeField] internal string m_ActionId; [SerializeField] internal string m_ActionName; }
        [Serializable] public class DeviceLostEvent : UnityEvent<PlayerInput> { }
        [Serializable] public class DeviceRegainedEvent : UnityEvent<PlayerInput> { }
        [Serializable] public class ControlsChangedEvent : UnityEvent<PlayerInput> { }
        [SerializeField] InputActionAsset m_Actions; [SerializeField] PlayerNotifications m_NotificationBehavior; [SerializeField] Object m_UIInputModule;
        [SerializeField] DeviceLostEvent m_DeviceLostEvent; [SerializeField] DeviceRegainedEvent m_DeviceRegainedEvent; [SerializeField] ControlsChangedEvent m_ControlsChangedEvent;
        [SerializeField] ActionEvent[] m_ActionEvents; [SerializeField] bool m_NeverAutoSwitchControlSchemes; [SerializeField] string m_DefaultControlScheme; [SerializeField] string m_DefaultActionMap;
        [SerializeField] int m_SplitScreenIndex; [SerializeField] Object m_Camera;
        [NonSerialized] InputActionMap mapa; [NonSerialized] string esquema;
        public InputActionAsset actions => m_Actions;
        public InputActionMap currentActionMap => mapa;
        public string currentControlScheme => esquema;
        void OnEnable() {
            InputSystem.jugadores.Add(this);
            if (mapa == null && !string.IsNullOrEmpty(m_DefaultActionMap)) SwitchCurrentActionMap(m_DefaultActionMap);
            else if (mapa != null) foreach (var a in mapa.m_Actions) a.espera = true;
        }
        void OnDisable() { InputSystem.jugadores.Remove(this); if (mapa != null) foreach (var a in mapa.m_Actions) a.Apaga(this); }
        public void SwitchCurrentActionMap(string n) {
            var m = m_Actions.FindActionMap(n);
            if (m == null) { Debug.LogError("No existe el mapa de botones " + n); return; }
            if (m == mapa) return;
            var antes = mapa; mapa = m;
            if (antes != null) foreach (var a in antes.m_Actions) a.Apaga(this);
            foreach (var a in m.m_Actions) { a.activa = false; a.espera = true; }   // lo que ya estaba pulsado no cuenta
        }
        public void SwitchCurrentControlScheme(string e, params InputDevice[] d) { esquema = e; InputSystem.Avisa(m_Actions, InputActionChange.BoundControlsChanged); }
        internal void Manda(InputAction a, InputAction.CallbackContext c) {
            if (m_NotificationBehavior == PlayerNotifications.InvokeUnityEvents) foreach (var e in m_ActionEvents) if (e.m_ActionId == a.m_Id) e.Invoke(c);
        }
        internal void Procesa() {
            var m = mapa; if (m == null) return;
            string g = m_Actions.Grupo(esquema);
            foreach (var a in m.m_Actions) { a.Procesa(g, this); if (m != mapa || !isActiveAndEnabled) return; }
        }
    }

    public static class InputActionRebindingExtensions {
        public static void ApplyBindingOverride(this InputAction a, int i, string ruta) { a.enlaces[i].m_OverridePath = ruta; InputSystem.Avisa(a, InputActionChange.BoundControlsChanged); }
        public static void RemoveBindingOverride(this InputAction a, int i) { ApplyBindingOverride(a, i, (string)null); }
        public static string GetBindingDisplayString(this InputAction a, int i, out string disp, out string control, InputBinding.DisplayStringOptions o = 0) {
            string r = a.enlaces[i].effectivePath ?? ""; int p = r.IndexOf(">/"); disp = control = null;
            if (p > 0) { disp = r.Substring(1, p - 1); control = r.Substring(p + 2); }
            return control ?? r;
        }
        // Mismo formato de texto que el original, para no romper partidas guardadas.
        public static string SaveBindingOverridesAsJson(this IInputActionCollection2 c) {
            var s = new StringBuilder("{\"bindings\":["); bool pri = true;
            foreach (var a in c) foreach (var b in a.enlaces) if (b.m_OverridePath != null) {
                if (!pri) s.Append(","); pri = false;
                s.Append("{\"action\":\"").Append(a.mapa.name).Append("/").Append(a.name).Append("\",\"id\":\"").Append(b.m_Id).Append("\",\"path\":\"").Append(b.m_OverridePath).Append("\",\"interactions\":\"\",\"processors\":\"\"}");
            }
            return pri ? "" : s.Append("]}").ToString();
        }
        static string Campo(string s, string n) { int i = s.IndexOf("\"" + n + "\":\""); if (i < 0) return null; i += n.Length + 4; return s.Substring(i, s.IndexOf('"', i) - i); }
        public static void LoadBindingOverridesFromJson(this IInputActionCollection2 c, string json, bool quita = true) {
            if (quita) foreach (var a in c) for (int i = 0; i < a.enlaces.Length; i++) a.enlaces[i].m_OverridePath = null;
            foreach (var t in (json ?? "").Split('}')) {
                string id = Campo(t, "id"), ruta = Campo(t, "path");
                if (id != null && ruta != null) foreach (var a in c) for (int i = 0; i < a.enlaces.Length; i++) if (a.enlaces[i].m_Id == id) a.enlaces[i].m_OverridePath = ruta;
            }
            InputSystem.Avisa(c, InputActionChange.BoundControlsChanged);
        }
        public static RebindingOperation PerformInteractiveRebinding(this InputAction a, int i = -1) => new RebindingOperation { accion = a, indice = i };
        public sealed class RebindingOperation : IDisposable {
            internal InputAction accion; internal int indice; bool suelto;
            readonly List<string> fuera = new List<string>(), cancela = new List<string>(); Action<RebindingOperation> alCancelar, alAcabar;
            public RebindingOperation WithControlsExcluding(string p) { fuera.Add(p); return this; }
            public RebindingOperation WithCancelingThrough(string p) { cancela.Add(p); return this; }
            public RebindingOperation OnCancel(Action<RebindingOperation> f) { alCancelar = f; return this; }
            public RebindingOperation OnComplete(Action<RebindingOperation> f) { alAcabar = f; return this; }
            public RebindingOperation Start() { InputSystem.cambio = this; suelto = false; return this; }
            public void Cancel() { if (InputSystem.cambio != this) return; InputSystem.cambio = null; alCancelar?.Invoke(this); }
            public void Dispose() { if (InputSystem.cambio == this) InputSystem.cambio = null; }
            internal void Mira() {
                InputControl c = null;
                foreach (var x in Gamepad.current.controles) if (x is ButtonControl && x.Magnitud >= InputSystem.Umbral) { c = x; break; }
                if (c == null) { suelto = true; return; }
                if (!suelto) return;   // primero hay que soltar el boton que abrio este cambio
                string r = "<Gamepad>/" + c.name;
                // Al cambiar una tecla o un boton del raton, el mando no sirve de respuesta: en la Vita solo se puede cancelar (START o circulo).
                bool sinMando = fuera.Contains("Gamepad");
                if (cancela.Contains(r) || sinMando && c.name == "buttonEast") { InputSystem.esperaSoltar = true; Cancel(); return; }
                if (sinMando || fuera.Contains(r)) return;
                InputSystem.esperaSoltar = true;
                InputSystem.cambio = null;
                accion.ApplyBindingOverride(indice, r);
                alAcabar?.Invoke(this);
            }
        }
    }
}
