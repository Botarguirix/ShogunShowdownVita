// Piezas propias que ocupan el lugar de metodos de Unity que dependen de reflexion.
// Una clase S_<Tipo> con un metodo estatico del mismo nombre sustituye al metodo original.
using System;
using System.Reflection;
using System.Runtime.CompilerServices;
using UnityEngine.Events;

namespace Vita {
    class Llamada : BaseInvokableCall {
        IntPtr fn; UnityEngine.Object destino; object fijo; bool dinamico;
        internal Llamada(IntPtr f, UnityEngine.Object o, object a, bool d) { fn = f; destino = o; fijo = a; dinamico = d; }
        public override void Invoke(object[] args) { if (destino != null) Metodos.Llama(fn, destino, dinamico ? args.Length > 0 ? args[0] : null : fijo); }
        public override bool Find(object o, MethodInfo m) => false;
    }
    static class Metodos {
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern IntPtr Busca(object o, string nombre);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern void Llama(IntPtr f, object o, object arg);
    }
    static class S_UnityEngine_Events_PersistentCall {
        static BaseInvokableCall GetRuntimeCall(PersistentCall c, UnityEventBase e) {
            if (c.m_CallState == UnityEventCallState.Off || c.m_Target == null) return null;
            IntPtr f = Metodos.Busca(c.m_Target, c.m_MethodName);
            if (f == IntPtr.Zero) return null;
            object a = null;
            switch (c.m_Mode) {
                case PersistentListenerMode.Object: a = c.m_Arguments.m_ObjectArgument; break;
                case PersistentListenerMode.Int: a = c.m_Arguments.m_IntArgument; break;
                case PersistentListenerMode.Float: a = c.m_Arguments.m_FloatArgument; break;
                case PersistentListenerMode.String: a = c.m_Arguments.m_StringArgument; break;
                case PersistentListenerMode.Bool: a = c.m_Arguments.m_BoolArgument; break;
            }
            return new Llamada(f, c.m_Target, a, c.m_Mode == PersistentListenerMode.EventDefined);
        }
    }
}
namespace Vita {
    static class Estados {  // avisos de entrada y salida de un estado de animacion
        static void Entra(UnityEngine.StateMachineBehaviour b, UnityEngine.Animator a, UnityEngine.AnimatorStateInfo i, int capa) { b.OnStateEnter(a, i, capa); }
        static void Sale(UnityEngine.StateMachineBehaviour b, UnityEngine.Animator a, UnityEngine.AnimatorStateInfo i, int capa) { b.OnStateExit(a, i, capa); }
    }
}
