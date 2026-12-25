// Sustituto propio y pequeno de Unity.Localization: lee las tablas originales a traves del motor.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using UnityEngine.Events;
using UnityEngine.Localization.Tables;
using UnityEngine.ResourceManagement.AsyncOperations;

namespace UnityEngine.Localization.Tables {
    [Serializable] public struct TableReference { [SerializeField] internal string m_TableCollectionName; public static implicit operator TableReference(string s) => new TableReference { m_TableCollectionName = s }; }
    [Serializable] public struct TableEntryReference { [SerializeField] internal long m_KeyId; [SerializeField] internal string m_Key; public static implicit operator TableEntryReference(string s) => new TableEntryReference { m_Key = s }; }
}
namespace UnityEngine.Localization.Events { [Serializable] public class UnityEventString : UnityEvent<string> { } }
namespace UnityEngine.Localization.Settings {
    public enum FallbackBehavior { UseProjectSettings, DontUseFallback, UseFallback }
    public interface ILocalesProvider { List<Locale> Locales { get; } }
    class Disponibles : ILocalesProvider { public List<Locale> Locales { get; } = new List<Locale>(); }
    public class LocalizationSettings {
        static Disponibles todos; static Locale actual;
        public static event Action<Locale> SelectedLocaleChanged;
        public static AsyncOperationHandle<LocalizationSettings> InitializationOperation => default(AsyncOperationHandle<LocalizationSettings>);
        public static ILocalesProvider AvailableLocales {
            get {
                if (todos == null) { todos = new Disponibles(); for (int i = 0; ; i++) { string c = VitaTextos.Idioma(i); if (c == null) break; todos.Locales.Add(new Locale(c)); } }
                return todos;
            }
        }
        static Locale Busca(string c) { foreach (var l in AvailableLocales.Locales) if (l.Identifier.Code == c) return l; return null; }
        public static Locale SelectedLocale {
            get { if (actual == null) actual = Busca(VitaTextos.DelSistema()) ?? Busca("en"); return actual; }
            set { if (actual == value) return; actual = value; SelectedLocaleChanged?.Invoke(value); }
        }
    }
}
namespace UnityEngine.Localization {
    static class VitaTextos {
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern string Idioma(int i);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern string DelSistema();
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern string Busca(string idioma, string tabla, long id, string clave);
    }
    public struct LocaleIdentifier { string m_Code; internal LocaleIdentifier(string c) { m_Code = c; } public string Code => m_Code; }
    public class Locale : ScriptableObject { LocaleIdentifier id; internal Locale(string c) { id = new LocaleIdentifier(c); } public LocaleIdentifier Identifier => id; }
    [Serializable] public class LocalizedReference {
        [SerializeField] TableReference m_TableReference; [SerializeField] TableEntryReference m_TableEntryReference; [SerializeField] Settings.FallbackBehavior m_FallbackState; [SerializeField] bool m_WaitForCompletion;
        public TableReference TableReference { get => m_TableReference; set => m_TableReference = value; }
        public TableEntryReference TableEntryReference { get => m_TableEntryReference; set => m_TableEntryReference = value; }
    }
    [Serializable] public class LocalizedString : LocalizedReference {
        [Serializable] internal class Variable { public string name; public long referencia; }
        [SerializeField] List<Variable> m_LocalVariables = new List<Variable>();
        public string GetLocalizedString() {
            string t = TableReference.m_TableCollectionName, k = TableEntryReference.m_Key; long id = TableEntryReference.m_KeyId;
            string r = VitaTextos.Busca(Settings.LocalizationSettings.SelectedLocale.Identifier.Code, t, id, k);
            if (string.IsNullOrEmpty(r)) r = VitaTextos.Busca("en", t, id, k) ?? r;   // como Unity: sin traducir o vacio, el texto ingles
            return r ?? "No translation found for '" + k + "' in " + t;
        }
        internal bool IsEmpty => string.IsNullOrEmpty(TableReference.m_TableCollectionName) || TableEntryReference.m_KeyId == 0 && string.IsNullOrEmpty(TableEntryReference.m_Key);
    }
}
namespace UnityEngine.Localization.Components {
    public abstract class LocalizedMonoBehaviour : MonoBehaviour { }
    public class LocalizeStringEvent : LocalizedMonoBehaviour {
        [SerializeField] LocalizedString m_StringReference = new LocalizedString(); [SerializeField] List<Object> m_FormatArguments = new List<Object>(); [SerializeField] Events.UnityEventString m_UpdateString = new Events.UnityEventString();
        [SerializeField] int registroVersion, registroCuantos;   // cola que Unity guarda para referencias; siempre vacia aqui
        void OnEnable() { Settings.LocalizationSettings.SelectedLocaleChanged += Cambia; Pon(); }
        void OnDisable() { Settings.LocalizationSettings.SelectedLocaleChanged -= Cambia; }
        void Cambia(Locale l) { Pon(); }
        void Pon() { if (!m_StringReference.IsEmpty) m_UpdateString.Invoke(m_StringReference.GetLocalizedString()); }
    }
}
