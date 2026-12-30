# Generar el port y usar las herramientas

Todo se ejecuta desde la carpeta del proyecto. Las órdenes `bash …` van en Git Bash; las `pwsh …`, en PowerShell 7.
Nada de esto cambia la carpeta del juego. Lo que se genera va a `build/` y `work/`, que **no se suben ni se comparten**: llevan partes del juego.

**Hilos (vitasdk):** enlazar `-Wl,--whole-archive pthread -Wl,--no-whole-archive`. Sin eso `std::mutex` no bloquea y `shared_ptr` cuenta sin protección, sin ningún aviso. Se ve con `arm-vita-eabi-nm programa | grep pthread_mutex_lock`: debe salir `T`, no `w`.

## 1. Qué instalar
| Qué | Para qué | Probado con |
|---|---|---|
| *Shogun Showdown* de Steam, versión 1.0.2.1 (build 20620547) | De ahí sale la lógica y todos los datos | Se comprueba con su SHA-256 |
| [Git para Windows](https://git-scm.com) | Ejecutar los `.sh` | — |
| [PowerShell 7](https://github.com/PowerShell/PowerShell) | Compilar `src/cs` y los `.ps1` (Windows PowerShell 5 no vale) | 7.7.1 |
| [Python 3](https://www.python.org) | Traductor y conversores | 3.12 |
| [MSYS2](https://www.msys2.org) en `C:\msys64` | CMake, Ninja y la versión de PC | gcc 16.2, cmake 4.4.5 |
| [VitaSDK](https://vitasdk.org) en `C:\vitasdk` | La versión de Vita | con vitaGL, vitaShaRK, SceShaccCgExt, mathneon, libvorbis, libogg, zlib y taiHEN |

Paquetes de MSYS2 (en su ventana UCRT64):
```bash
pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,libvorbis,libogg,zlib}
```
Solo para las pruebas con imágenes:
```powershell
py -3 -m pip install pillow numpy
```

Si algo está en otro sitio, se dice con variables:
| Variable | Qué es | Si no se pone |
|---|---|---|
| `SHOGUN_DATOS` | Carpeta `ShogunShowdown_Data` | La de Steam en `C:/Program Files (x86)` |
| `VITASDK` | Carpeta de VitaSDK | `C:/vitasdk` |
| `PYTHON` | Programa de Python | El que encuentre `py -3` |

## 2. Generar el VPK y los datos (lo normal)
```powershell
.\CONVERTIR.bat   # doble clic, o arrastra encima la carpeta del juego. Hace lo mismo que la orden de abajo
pwsh tools/convierte.ps1 -Juego "C:\Program Files (x86)\Steam\steamapps\common\Shogun Showdown"
```
1. Comprueba la versión del juego y que no falte nada.
2. Traduce la lógica y compila (la primera vez, cerca de 25 minutos en total). Si falla, el motivo queda en `convierte.log`.
3. Copia los datos necesarios y prepara el sonido y las imágenes.

Resultado en `build/personal/` (o en `-Salida "<carpeta nueva>"`; tiene que estar vacía):
- `shogun.vpk`: se instala con VitaShell.
- `ux0_data/shogunshowdown/`: se copia dentro de `ux0:data/`.
- `LEEME.txt`: qué lleva ese VPK (lógica traducida sí, atajos nativos no, imágenes propias o del proyecto).

Imágenes propias: carpeta `imagenes` en la raíz (o `-Imagenes "<carpeta>"`) con `icono.png`, `portada.png`, `fondo.png`, `logo.png` o `carga.png`. Se preparan en `build/arte_personal/` (`tools/haz_livearea.py --arte ... --salida ...`, necesita Pillow) y CMake las toma con `-DARTE` (`SHOGUN_ARTE` en `compila.sh`); los archivos del repositorio no cambian.

En la consola hace falta `ur0:data/libshacccg.suprx`. El primer arranque tarda más: prepara los gráficos y los guarda en `ux0:data/shogunshowdown/graficos/`.

### Los datos, directamente en la Vita (desde la 00.14)
En vez de preparar los datos en el PC, se puede copiar el contenido de la carpeta `Shogun Showdown` de Steam en `ux0:data/shogunshowdown/` (hacen falta `UnityPlayer.dll` y `ShogunShowdown_Data`). Al abrir el juego, la Vita crea `cabeceras.bin` y `texturas.bin`. Al terminar se pueden borrar los `*.assets.resS` y `UnityPlayer.dll`. El VPK sigue saliendo del convertidor.
- El mismo código en PC: `build/pc/shogun_pc.exe --prepara <carpeta del juego> <carpeta _Data>`. Escribe en la carpeta `_Data` que se le da: usar una copia, nunca la de Steam.
- `opciones.txt` con `foto` guarda la pantalla de la primera vez en `foto_carga.bmp`.

## 3. Compilar mientras se desarrolla
```bash
bash tools/compila.sh vita      # build/vita/shogun.vpk
bash tools/compila.sh pc        # build/pc/shogun_pc.exe, sin ventana, para pruebas
bash tools/compila.sh todo      # las dos
bash tools/compila.sh prueba    # comparador con el juego original (apartado 6)
bash tools/compila.sh vmpc      # build/pc/shogun_vm.exe y prueba_vm.exe: no traducen nada, leen las librerías del juego
bash tools/compila.sh vmvita    # build/vita_vm/shogun.vpk, sin código del juego dentro
```
Solo recompila lo que cambió. No lanzar dos a la vez: comparten `build/gen`.

**Cómo funciona:** `tools/compila_cs.ps1` compila `src/cs` → `tools/traductor/traduce.py` pasa la lógica .NET del juego a C++ en `build/gen` → se compila junto al motor de `src/`.

| Para cambiar… | Dónde |
|---|---|
| Qué se traduce (escenas, piezas omitidas) | `tools/traduccion.sh` |
| Una función interna de Unity que falta | `src/rt/`, con el nombre `n_<Tipo>_<Metodo>`; el traductor la encuentra solo |
| El comportamiento de un método del juego | `src/cs/Juego.cs`: clase `S_<Tipo>` y método con el mismo nombre. Si dentro se llama a ese mismo método, se ejecuta el del juego: **así no se copia su código** |
| Versión y nombre | `CMakeLists.txt` |

**Versión «máquina»** (`vmpc`, `vmvita`): `src/vm/cil.cpp` lee las librerías .NET, `clases.cpp` coloca las clases, `compila.cpp` prepara cada función la primera vez que se usa, `corre.cpp` la ejecuta y `datos.cpp` lee los datos de los guiones. `tools/genera_nativas.py` une solas las funciones `n_*` de `src/rt`. En la Vita hace falta `ShogunShowdown_Data/Managed`. Lo que cambie en `src/rt` vale para las dos versiones: para leer un campo de una clase del juego usar `CAMPO(...)` y para llamar a su lógica `logica<...>(...)`, nunca `O_*` directamente.

**Funciones por adelantado:** `recursos/funciones.txt` dice cuáles preparar mientras se ve la portada (`src/vm/aprende.cpp`). Si cambia `src/cs`, las líneas de esas librerías dejan de valer (el juego va igual, con algún tirón más) y hay que rehacerla: jugar con `shogun_vm.exe` y `APRENDE=lista.txt` (una lista nueva por partida), pasar los menús con `EXE=build/pc/shogun_vm.exe bash tools/pruebas_menu.sh` y juntarlo todo con `py -3 tools/junta_funciones.py recursos/funciones.txt <listas>`. Para probarla en PC: `FUNCIONES=recursos/funciones.txt ADELANTA=2000` (microsegundos por cuadro); con `TIEMPOS=1` se ven las que aún faltan.

**Buscar tirones:** compilar `corre.cpp` y `main_pc.cpp` con `-DVMPERF`, enlazar con el resto de `build/pc/obj_vm` y jugar con `TIEMPOS=12`: cada cuadro que pase de 12 ms sale desglosado por función.

Si cambia `tools/texturas.py` hay que rehacer los datos y volver a copiarlos:
```bash
py -3 tools/prepara_datos.py "<carpeta del juego>" "<copia de ShogunShowdown_Data para la Vita>"
```
Deja `cabeceras.bin` (sin él no hay sonido) y `texturas.bin`. Para tener sonido también en PC, copiar `cabeceras.bin` a `work/datos/`.

## 4. Probar en PC
```bash
PARTIDA=work/partida_pc IDIOMA=es FOTOS=100,200 build/pc/shogun_pc.exe "<ShogunShowdown_Data>" level0 work/foto.bmp 300
```
Juega 300 cuadros y deja `work/foto.bmp` (el último) y `work/foto_100.bmp`, `work/foto_200.bmp`. La carpeta de `PARTIDA` debe existir y ser propia: **nunca la de Steam**.

| Variable | Qué hace |
|---|---|
| `PARTIDA=` | Carpeta de guardado |
| `IDIOMA=es` | Idioma del sistema |
| `BOTONES=` | Archivo de pulsaciones (ver abajo) |
| `FOTOS=100,200` | Guarda esos cuadros |
| `SONIDO=salida.wav` | Guarda el sonido |
| `CABECERAS=` | Carpeta de `cabeceras.bin` (si no, `work/datos`) |
| `AZAR=1798200000` | Fija el azar: dos partidas salen idénticas |
| `MODS=carpeta` | Usa el `mods.ini` y `fuentes/` de esa carpeta; sin esto, todo original |
| `POLVOS=1` | Lista los grupos de partículas y estelas |
| `PILA=1` | Dice dónde nace cada error; añadir `2>&1 \| py -3 tools/pila.py` para ver nombres |
| `TANDAS=1` | Lista lo que se pinta y cuánto ocupa |
| `TIEMPOS=1` | Avisa de los cuadros que tardan más de 2 ms |
| `TRAZA=1` | Lista los cambios de imagen |
| `PERFIL=archivo` | Mide dónde se va el tiempo; se lee con `py -3 tools/perfil.py archivo` |
| `LIMPIA_SIEMPRE=1` | Fuerza la limpieza de memoria en cada cuadro |

### Pulsaciones y jugador automático
```bash
py -3 tools/pulsa.py botones.txt 150 50 x x abajo x "nada*6" bot1
```
Desde el cuadro 150, una pulsación cada 50. Nombres: `x o c t` (✕ ○ □ △), `arriba abajo izq der`, `l r l2 r2`, `start select`, `ti td` (tocar a la izquierda o a la derecha), `nada`; `nombre*n` repite.

`bot<n>` juega solo desde ahí, con `n = semilla + 1000 × opción`, más `10 × héroe + día` dentro de la opción:
| Opción | Qué hace |
|---|---|
| 0 | Juego normal |
| 100 | Rápido |
| 200 | Prueba todas las fichas (las cambia a la fuerza: provoca errores que no son del port) |
| 300 | Hace salir a todos los enemigos |
| 400 | Salta de jefe en jefe (el error de `MicroMap.ExitRoom` es del salto) |

Ejemplo: `bot400004` es la opción 400 con la semilla 4. El jugador automático da monedas y desbloquea cosas: usar siempre una copia de la partida.

### Comprobaciones hechas
| Orden | Qué comprueba |
|---|---|
| `bash tools/pruebas_menu.sh` | Recorre todos los menús. Tarda alrededor de 1 minuto; fotos en `work/capturas`, registros en `work/pr` |
| `bash tools/juega_partidas.sh <exe> <nombre>` | Juega 4 partidas repetibles y guarda fotos y sonido en `work/partidas/<nombre>` |
| `py -3 tools/compara_partidas.py <nombre1> <nombre2>` | Dice si dos versiones se ven y suenan igual |
| `cmake -DMAQUINA=ON -DVIGILA=ON` (carpeta aparte, p. ej. `build/vita_vig3`) | Versión que busca parones: `src/vita/vigila.cpp` apunta en `vigila.txt` qué función, archivo o petición de memoria estaba en marcha. No publicar |
| `TARJETA=ms` (PC) | Imita una tarjeta lenta al guardar |
| `pwsh tools/ensayo_vm.ps1` y `build/pc/prueba_vm.exe build/vm <Managed> build/vm/ensayo.txt` | Compara la máquina con .NET en 301 casos. `SINJUNTAR=1` (PC) apaga la copia de funciones pequeñas, para buscar un fallo |
| `RITMO=40` delante de `juega_partidas.sh` | El sonido avanza como si el juego fuera a 40 FPS, como en la consola |
| `build/pc/prueba_vm.exe build/cs <Managed> work/casos.txt` | Compara la máquina con el juego original en 3.120 cálculos |
| `py -3 tools/mosaico.py <nombre> 100,200` | Junta varias fotos de `work/capturas` en una |

**Antes y después de un cambio:** guardar una copia de `shogun_pc.exe`, hacer el cambio, compilar y:
```bash
bash tools/juega_partidas.sh build/pc/antes.exe antes
bash tools/juega_partidas.sh build/pc/shogun_pc.exe ahora
py -3 tools/compara_partidas.py antes ahora
```
Necesita en `work/base/` una partida con el tutorial terminado (`Options.dat` y `SaveData.dat`): sirve la de `ux0:data/shogunshowdown/partida/` o la de una carpeta `PARTIDA`.

## 5. Probar en Vita3K
Vita3K propio en `work/vita3k/`: el programa en `emu/` y `config.yml` al lado, con `pref-path` apuntando a `work\vita3k\fs\` y `backend-renderer: OpenGL`. Los datos van en `work/vita3k/fs/ux0/data/shogunshowdown/`.
```powershell
pwsh tools/vita3k.ps1 -Nombre prueba -Segundos 25
```
Instala el VPK, lo abre, guarda `work/capturas/prueba.png`, lo cierra y enseña el registro. Con `-Dejar` sigue abierto y dice su PID, para mandarle teclas:
```powershell
pwsh tools/teclas_v3k.ps1 -Id 1234 -Teclas Space,Down,X -Nombre menu
```
Space = ✕, X = ○, C = △, Z = □. `tools/compara_instante.py <_Data> <captura.png> <desde> <hasta>` busca qué cuadro de PC coincide con una captura.

Los tiempos y la memoria de vídeo de Vita3K **no valen** para la consola. Si la captura de la ventana sale negra, usar `fotos.txt`.

## 6. Probar en la Vita
Cada compilación da dos VPK con el mismo programa: `shogun.vpk` (de jugar, `SHGN00001`) y `shogun_pruebas.vpk` (`SHGN00002`). **Los archivos de prueba de esta tabla solo los mira el de pruebas.** Comparten datos y partida: guardar la partida antes y reponerla después.

Archivos opcionales en `ux0:data/shogunshowdown/`. **Borrarlos al terminar.**
| Archivo | Qué hace |
|---|---|
| `botones.txt` | Pulsaciones de `tools/pulsa.py`; el juego se maneja solo |
| `fotos.txt` | Números de cuadro; deja `foto_<n>.bmp` |
| `azar.txt` | Un número (p. ej. `1798200000`): la partida sale siempre igual. Solo para pruebas |
| `opciones.txt` | `medir`: tiempo de cada etapa de dibujo (va más lento). `banco`: coste de cada operación. `sonidoviejo`: el hilo del sonido cierra él los sonidos que acaban, como antes (con el VPK de pruebas el registro dice además en qué se va cada pico). `mando`: anota cada botón que llega, por las dos lecturas de la consola |
| `ver.txt` | Enseña todas las láminas a la vez |

En `botones.txt`, `vitaL`, `vitaR`, `toqueIzq` y `toqueDer` son los controles propios de la Vita; el reparto de cada uno está en `Gamepad.Lee` (`src/cs/Entrada.cs`) y sus dibujos en `S_InputGlyphs` (`src/cs/Juego.cs`) y `src/unity/botones.cpp`. Ese archivo redibuja tres láminas al leerlas: `GamepadGlyphs` (botones), `GamepadShape` (la Vita de Opciones › Mando) y `ControlsButton` (icono). `HOJA=GamepadGlyphs` en PC guarda la lámina ya cambiada en `build/tmp`.

Los ajustes del menú MODS se guardan en `mods.ini` (no hay que borrarlo; sin él, todo original): `font`, `fontname` (manda el nombre si cambia el número), `particles` 0 original, 1 menos, 2 ninguna; `trails`, `glow`, `vignette`, `airlight`, `touch` y `fps`, 0 o 1. Las fuentes propias van en `fuentes/*.ttf`.

`registro.txt` se rehace en cada arranque. Cada pocos segundos dice:
- `fps`, tiempo del procesador (`CPU`), de la lógica y refrescos perdidos;
- `partes`: preparar, componer, pintar y entregar; y los relojes;
- `limite`: qué frena, `[CPU-bound]` o `[GPU-bound]`;
- `recursos`: uso de cada núcleo, memoria y sonido por cuadro.

Al enviar archivos con vita-agent: si se manda otra vez el mismo archivo al mismo sitio tras borrarlo en la consola, puede responder `verified:true` sin copiarlo. Usar un `--transfer-state` nuevo.

### Menú MODS por dentro
- `src/mods/mods.cpp`: menú, ajustes y letras. `ttf.cpp` lee `.ttf`; `src/vita/letras_vita.cpp`, las fuentes de la consola.
- Cada letra se redibuja **dentro de su hueco** de la lámina original al leerla, así que medidas y textos no se mueven. Las láminas pequeñas pasan al doble de detalle; las dos asiáticas no.
- Los recortes solo quitan dibujo. Para demostrarlo, jugar lo mismo con y sin ellos: el sonido debe salir idéntico y las fotos no.
```bash
bash tools/juega_partidas.sh build/pc/shogun_pc.exe original
MODS=work/mods/rec bash tools/juega_partidas.sh build/pc/shogun_pc.exe recortes
py -3 tools/compara_partidas.py original recortes
```
- En Vita3K las cuatro fuentes de la consola pueden salir con `(?)`: faltan sus archivos en el emulador.

## 7. Herramientas de estudio
Solo leen la copia de Steam.
| Orden | Qué hace |
|---|---|
| `py -3 tools/medir_unity.py <_Data>` | Cuenta objetos, imágenes y sonidos |
| `py -3 tools/componentes_unity.py <_Data>` | Cuenta guiones, sombreadores y materiales |
| `py -3 tools/mira_anim.py <_Data> [nombre]` · `mira_part.py <_Data> [-v]` | Leen animaciones y partículas y comprueban que cuadran |
| `py -3 tools/icall_unity.py <UnityPlayer.dll> <Tipo::Metodo>` | Localiza una función interna de Unity para entender cómo se comporta |
| `bash tools/cobertura.sh` | Traduce el juego entero y dice qué falta; informe en `build/gen_todo/informe.txt` |

**Cálculos contra el juego original**, en este orden:
```bash
bash tools/compila.sh prueba
pwsh tools/prueba_original.ps1
build/pc/prueba.exe --prueba work/casos.txt work/distintos.txt
```

**Sonido:** descodifica los 150 sonidos y comprueba que al repetirse suenan igual.
```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
g++ -std=c++17 -O2 -Isrc tools/prueba_audio.cpp src/audio/*.cpp -static -o build/pc/prueba_audio.exe -lvorbis -logg
build/pc/prueba_audio.exe "<ShogunShowdown_Data>" work/datos
```

## 8. Compartir
- `python tools/haz_livearea.py`: rehace icono, portada, LiveArea y `recursos/carga.pal` desde `recursos/arte`.
- `python tools/zip_vita.py <shogun.vpk> <carpeta _Data preparada>`: zip **personal** para otra Vita en `build/zip_vita/`. Nunca se sube.
```bash
py -3 tools/haz_livearea.py     # rehace el icono y la LiveArea (arte propio)
py -3 tools/haz_publico.py      # build/publico/ShogunShowdownVita-<versión>-convertidor.zip
```
`haz_publico.py` se niega si encuentra rutas personales, direcciones o correos. **El VPK nunca se comparte**: lleva la lógica traducida del juego.

## Si algo falla
| Qué se ve | Qué hacer |
|---|---|
| «esta no es la version 1.0.2.1» | Verificar los archivos en Steam; otras versiones no están probadas |
| `Falta build/gen` | Usar `tools/compila.sh vita`, no `cmake` a mano |
| Juego sin sonido | Falta `cabeceras.bin` en `ShogunShowdown_Data` |
| Letras o imágenes que faltan | `texturas.bin` de una versión anterior: rehacerlo con `prepara_datos.py` |
| El juego se maneja solo | Quedó un `botones.txt` en la consola |
| Se cierra al arrancar en la Vita | Comprobar `ur0:data/libshacccg.suprx` y mirar `registro.txt` |
