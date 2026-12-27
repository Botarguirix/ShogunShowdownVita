// Cambios del juego para la Vita: valores de fabrica y dibujos de los botones.
// Un metodo de S_<Tipo> sustituye al del juego; si dentro llama a ese mismo metodo, se ejecuta el del juego.
using System.Collections.Generic;
using System.Text;
using UnityEngine;

namespace Vita {
    static class S_GameInitialization {
        // La primera vez (aun con teclado y raton) se elige el mando.
        static void PCInitialization(GameInitialization g) {
            Options o = Globals.Options;
            if (!Options.IsGamepad(o.controlScheme)) o.controlScheme = o.gamepadScheme;
            o.gamepadGlyphs = Options.GamepadGlyphs.Playstation;   // todas las marcas ensenan los botones de la Vita; las otras guardan SEL y STA
            g.PCInitialization();
        }
    }
    static class S_Hand {
        // Con la mano vacia fuera del combate, el juego pediria la ficha -1 en cada cuadro.
        static void UpdateSelectedNavigateTargetAfterHandStateUpdate(Hand h) {
            if (h.TCC.NTiles == 0 && !CombatManager.Instance.CombatInProgress) h.SelectedTarget.Select();
            else h.UpdateSelectedNavigateTargetAfterHandStateUpdate();
        }
    }
    static class Pantalla { internal static bool Tactil => UnityEngine.InputSystem.VitaMando.Lee(28) > 0; }   // ajuste del menu MODS
    static class S_InputManager {
        static bool antes = true;
        // Al cambiar el tactil en MODS, las ayudas pasan a ensenar el otro boton.
        static void Update(InputManager m) {
            m.Update();
            if (Pantalla.Tactil == antes || EventsManager.Instance == null) return;
            antes = !antes; EventsManager.Instance.UpdateControlsUI.Invoke();
        }
    }
    static class S_InputGlyphs {
        // "Tocar la pantalla" y "L+R" ocupan los huecos de pulsar las palancas, que la Vita no tiene (Mundo::pixeles).
        const string Toque = "<Gamepad>/rightStickPress", LyR = "<Gamepad>/leftStickPress";
        static Sprite GlyphForBindingPath(InputGlyphs g, string ruta, InputGlyphs.GlyphSize t) {
            bool clasico = Globals.Options.gamepadScheme == Options.ControlScheme.GamepadLegacy;
            if (ruta == (clasico ? Toque : "<Gamepad>/rightShoulder")) return g.Glyphs[Pantalla.Tactil ? Toque : clasico ? LyR : "<Gamepad>/rightStick/up"].small;
            if (clasico && ruta == "<Gamepad>/buttonNorth") return g.Glyphs["<Gamepad>/leftStick/up"].small;   // girarse
            if (clasico && ruta == "<Gamepad>/rightTrigger") ruta = "<Gamepad>/buttonNorth";              // coger ficha
            if (t == InputGlyphs.GlyphSize.Small && (ruta == "<Gamepad>/select" || ruta == "<Gamepad>/start"))   // letreros SEL y STA
                return ((GamepadGlyph)g.Glyphs[ruta == "<Gamepad>/select" ? "<Gamepad>/leftTrigger" : "<Gamepad>/rightTrigger"]).smallSwitch;
            return g.GlyphForBindingPath(ruta, t);
        }
    }
    // Los dibujos de boton son siempre los de la Vita: la opcion lo dice y no cambia.
    static class S_GamepadGlyphsMenuItem {
        static void SelectNext(GamepadGlyphsMenuItem m, int paso) { }
        static void UpdateState(GamepadGlyphsMenuItem m) {
            m.text.text = Utils.LocalizationUtils.LocalizedString("Menu", "GamepadGlyphs_Name") + " PS Vita";
        }
    }
    // Opciones > Mando: cada letrero en su sitio de la Vita (medidas del dibujo de botones.cpp, con el centro en 0,0).
    static class S_ButtonPrompt {
        static void UpdateState(ButtonPrompt b) {
            Transform g = b.transform.parent, lienzo = g != null ? g.parent : null;
            if (lienzo == null || lienzo.parent == null || lienzo.parent.name != "GamepadControlsDisplay") { b.UpdateState(); return; }
            bool clasico = Globals.Options.gamepadScheme == Options.ControlScheme.GamepadLegacy, fuera = false;
            float x = 0, y = 0, letrero = b.text.rectTransform.anchoredPosition.x;
            switch (b.name) {
                case "ButtonNorth": x = 61; y = 17; letrero = 47; fuera = clasico; break;   // en Antigua, girarse va con la palanca y el triangulo coge ficha
                case "ButtonEast": x = 70; y = 8; letrero = 38; break;
                case "ButtonSouth": x = 61; y = -1; letrero = 47; break;
                case "ButtonWest": x = 52; y = 8; break;
                case "LeftTrigger": x = -60; y = 38; b.bindingPath = clasico ? "rightStickPress" : "leftTrigger"; if (clasico) { x = 34; y = -12; } break;   // informacion
                case "LeftShoulder": x = -60; y = 38; fuera = !clasico; break;
                case "RightTrigger": x = 60; y = 38; if (clasico) { x = 61; y = 17; letrero = 63; } break;
                case "RightShoulder": x = 60; y = 38; if (!clasico) { if (Pantalla.Tactil) { x = -30; y = -12; } else { x = 61; y = -16; letrero = 63; } } break;
                default: ((RectTransform)g).anchoredPosition = new Vector2(g.name == "LeftStick" ? -96 : 140, 0); b.UpdateState(); return;
            }
            b.UpdateState();
            ((RectTransform)b.transform).anchoredPosition = new Vector2(x, y) - ((RectTransform)g).anchoredPosition;
            b.text.rectTransform.anchoredPosition = new Vector2(letrero, b.text.rectTransform.anchoredPosition.y);
            if (fuera) b.image.enabled = b.text.enabled = false;
        }
    }
    // El juego usa expresiones regulares solo en estos dos sitios: hechos a mano, sin arrastrar esa biblioteca.
    static class S_DioramaData_DioramaUtils {
        // Cada frase empieza por [L] o [R] y llega hasta la siguiente que empiece linea con esa marca.
        static List<string> GetConversationLines(int dia) {
            string s = Utils.LocalizationUtils.LocalizedString("ShopAndNPC", "Diorama_Day_" + dia);
            var r = new List<string>(); int i = Marca(s, 0, false);
            while (i >= 0) { int f = Marca(s, i + 3, true); r.Add((f < 0 ? s.Substring(i) : s.Substring(i, f - i)).Trim()); i = f; }
            return r;
        }
        static int Marca(string s, int i, bool linea) {
            for (; i + 2 < s.Length; i++) if (s[i] == '[' && (s[i + 1] == 'L' || s[i + 1] == 'R') && s[i + 2] == ']' && (!linea || s[i - 1] == '\n')) return i;
            return -1;
        }
    }
    static class S_Utils_TextUitls {
        static string StripStringOfTMPRichTextTags(string s) {
            var b = new StringBuilder(s.Length);
            for (int i = 0; i < s.Length; i++) {
                if (s[i] == '<') { int f = i + 1; while (f < s.Length && s[f] != '>' && s[f] != '\n') f++; if (f < s.Length && s[f] == '>') { i = f; continue; } }
                b.Append(s[i]);
            }
            return b.ToString();
        }
    }
}
