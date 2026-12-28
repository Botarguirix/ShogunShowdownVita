# Shogun Showdown PSVITA

**`ULTRA IA VIBECODED!`** · [Español](#español) · [English](#english)

## Español
Motor propio para PS Vita (no es un emulador) que ejecuta **tu copia legal** de *Shogun Showdown*. La propia consola lee la lógica, las imágenes y el sonido de tus archivos.

**Versión 1.0.2** · Title ID `SHGN00001` · Estado: ronda los 36 FPS en los combates del primer día con los relojes de fábrica, sin llegar a los 60 previstos, y da tirones (hasta 2,4 s) la primera vez que usa algo. El menú MODS, los dibujos de los botones y los controles «Por defecto» se han visto en la Vita con pulsaciones enviadas desde el PC; los otros dos repartos, solo en PC y en el emulador Vita3K. No se ha probado una partida completa en la Vita. Detalles en [ROADMAP](docs/ROADMAP.md).

### 🤖 Proyecto 100 % "vibecoded"
Todo el código, las herramientas, las pruebas y la documentación los ha escrito una IA. El usuario dirige, prueba en la consola y da su opinión. Puede haber errores que nadie ha revisado a mano.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.6** y **Claude Sonnet 5.6** (Anthropic), con Claude Code | Diseño, código, pruebas y documentación |

### ⚠️ Aviso legal
- **Este proyecto no apoya ni facilita la piratería.** Hace falta tu propia copia comprada en Steam. No pidas ni compartas archivos del juego.
- El VPK no lleva código, datos, música ni textos del juego. Las únicas imágenes suyas son las de presentación (icono, portada y pantalla de carga), que son de sus autores.
- Existe además una versión «traducida», algo más rápida, que cada persona compila en su PC. Esa sí lleva lógica del juego: es solo para ti, no la compartas.
- Proyecto de aficionados, sin ánimo de lucro y sin relación con los autores del juego, Steam ni Sony.

### Versión de Steam necesaria
| Dato | Valor |
|---|---|
| App ID | 2084000 |
| Versión / build | 1.0.2.1 / 20620547 |
| `ShogunShowdown_Data\Managed\Assembly-CSharp.dll` | 811.008 bytes |
| SHA-256 | `5a8f16801410e4ad3e3d510443fdce2875110ce3c7e243f1ddc83d3294bce8f0` |

```powershell
Get-FileHash "C:\Program Files (x86)\Steam\steamapps\common\Shogun Showdown\ShogunShowdown_Data\Managed\Assembly-CSharp.dll" -Algorithm SHA256
```

### Requisitos
- PS Vita con HENkaku/Ensō, VitaShell y `libshacccg.suprx` en `ur0:data/`. Unos 450 MB libres en `ux0:` al copiar el juego (se pueden recuperar unos 300 después).
- El port no cambia los relojes. Subirlos (el objetivo es 500/222 MHz) es decisión tuya: más calor y desgaste.

### Instalación
1. Instala `shogun.vpk` ([Releases](https://github.com/Botarguirix/ShogunShowdownVita/releases)) con VitaShell.
2. Copia **el contenido** de tu carpeta `Shogun Showdown` de Steam en `ux0:data/shogunshowdown/`. Hacen falta `UnityPlayer.dll` y la carpeta `ShogunShowdown_Data` entera.
3. Abre el juego. La primera vez prepara el sonido y las imágenes (alrededor de minuto y medio): no lo cierres. Si falta algo o es de otra versión, lo dice en pantalla.

Después se pueden borrar `UnityPlayer.dll` y los archivos `*.assets.resS`. La carpeta `Managed` hace falta siempre.

**Versión traducida o «personal» (opcional, desde el PC):** lleva la lógica del juego traducida a partir de tu copia, así que no se comparte. No se ha probado en la Vita con las versiones 1.0 a 1.0.2. Necesita los programas de [Qué instalar](docs/HERRAMIENTAS.md#1-qué-instalar).
1. Descarga el zip de [Releases](https://github.com/Botarguirix/ShogunShowdownVita/releases), descomprímelo y haz doble clic en `CONVERTIR.bat`. Si el juego no está en la carpeta normal de Steam, arrastra la carpeta `Shogun Showdown` encima. Puede tardar cerca de media hora y no cambia nada en la carpeta del juego. Por órdenes: `pwsh tools/convierte.ps1 -Juego "C:\...\Shogun Showdown"`.
2. Instala `build\personal\shogun.vpk` con VitaShell.
3. Copia la carpeta `shogunshowdown` de `build\personal\ux0_data` dentro de `ux0:data/`.

Al terminar dice qué lleva el VPK y lo guarda en `build\personal\LEEME.txt`.

**Imágenes propias (opcional):** crea una carpeta `imagenes` junto a `CONVERTIR.bat` y pon en ella las que quieras cambiar, de cualquier tamaño (se recortan sin deformar): `icono.png`, `portada.png`, `fondo.png` (LiveArea), `logo.png` (botón «Iniciar», con fondo transparente) y `carga.png`. Las que no pongas son las del proyecto.

La primera vez que se abre tarda más, porque prepara los gráficos. Las partidas se guardan en `ux0:data/shogunshowdown/partida`.

### Controles
| Acción | Botón |
|---|---|
| Elegir | Cruceta o palanca izquierda |
| Moverse | L / R |
| Mapa | SELECT |
| Información | Tocar la pantalla. Con el táctil apagado en MODS: palanca derecha hacia arriba |
| Menú MODS | SELECT + START (primero SELECT) |
| Resto de acciones | Las que indica el juego en pantalla, con los dibujos de los botones de la Vita |

Se cambia el reparto en Opciones › Controles › Mando. Con el reparto «Antigua»:

| Acción | Botón |
|---|---|
| Moverse | Cruceta o palanca izquierda, a los lados |
| Girarse / esperar | Cruceta o palanca izquierda, arriba / abajo (esperar, también ○) |
| Elegir ficha | L / R o palanca derecha |
| Coger ficha | Mantener △; con L / R se cambia de sitio en la cola |
| Información | Tocar la pantalla. Con el táctil apagado en MODS: L + R a la vez |

### Menú MODS
La partida se para mientras está abierto. Todo empieza en «Original» y nada cambia las reglas del juego.
- **Fuente:** la original, cuatro de la propia consola y 15 incluidas. Para añadir otras, copia archivos `.ttf` (2 MB como máximo) en `ux0:data/shogunshowdown/fuentes/` y reinicia el juego. Las letras que le falten a una fuente se quedan como en el original (japonés, chino y coreano siempre).
- **Recortes de imagen:** partículas, estelas, resplandor, bordes oscuros y rayos de luz.
- **Táctil** y **Ver FPS.**

### Compilar
```bash
bash tools/compila.sh vita
```
Cómo generar todo y usar cada herramienta: **[docs/HERRAMIENTAS.md](docs/HERRAMIENTAS.md)**.

### Créditos
*Shogun Showdown* es de sus autores (Roboatino). Hecho con [VitaSDK](https://vitasdk.org), [vitaGL](https://github.com/Rinnegatamante/vitaGL), vitaShaRK, libvorbis/libogg, zlib y stb_truetype (dominio público). Fuentes del menú MODS: SIL Open Font License 1.1; autores y licencias en `recursos/fuentes/licencias/`.

### Documentación
[Herramientas](docs/HERRAMIENTAS.md) · [Estado y medidas](docs/ROADMAP.md) · [Viabilidad](docs/VIABILIDAD.md)

## English
A custom PS Vita engine (not an emulator) that runs **your own legal copy** of *Shogun Showdown*. The console itself reads the logic, images and sound from your files.

**Version 1.0.2.** Around 36 FPS in first-day combat on hardware with stock clocks, with stutters up to 2.4 s the first time something is used; the 60 FPS target is not reached yet and a full run has not been tested on the console. The MODS menu, button art and default controls have been seen on a Vita using input sent from the PC; the other two layouts only on PC and in the Vita3K emulator.

- **100 % vibecoded:** all code, tools, tests and docs were written by **Claude Opus 5.6** and **Claude Sonnet 5.6** (Anthropic) with Claude Code. The user directs and tests.
- **Legal:** this project does not support piracy. The VPK contains no game code, data, music or text; the only game images are the presentation ones (icon, splash and loading screen), which belong to their authors. The optional PC-translated build does contain game logic and is for your personal use only. Not affiliated with the game's authors, Steam or Sony.
- **Required version:** Steam App ID 2084000, version 1.0.2.1, build 20620547 (hash above).
- **Install:** install `shogun.vpk`, copy the **contents** of your Steam `Shogun Showdown` folder into `ux0:data/shogunshowdown/` and open the game; the first launch prepares sound and images (about a minute and a half).
- **Optional translated build:** install the tools listed in [docs/HERRAMIENTAS.md](docs/HERRAMIENTAS.md) (Spanish), double-click `CONVERTIR.bat` (or drop the game folder onto it), install `build\personal\shogun.vpk` and copy `shogunshowdown` from `build\personal\ux0_data` into `ux0:data/`. This personal VPK contains game logic (do not share it) and has not been tested on a console with 1.0 to 1.0.2. Optional own art: put `icono.png`, `portada.png`, `fondo.png`, `logo.png` or `carga.png` in an `imagenes` folder next to `CONVERTIR.bat`. `ur0:data/libshacccg.suprx` is required.
- **MODS menu:** hold SELECT and press START. Fonts (original, 4 system fonts, 15 bundled under SIL OFL 1.1, or your own `.ttf` in `ux0:data/shogunshowdown/fuentes/`), optional visual cuts, touch and FPS counter. Everything defaults to "Original" and no option changes gameplay.
- **Controls:** L / R move, D-pad or left stick selects, SELECT opens the map, touch the screen for info (right stick up if touch is off in MODS). In the "Legacy" layout, hold △ to grab a tile and press L + R for info if touch is off.
- **Clocks:** the port never changes them; raising them is your choice and means more heat and wear.
