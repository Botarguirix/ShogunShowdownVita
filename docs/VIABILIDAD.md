# Viabilidad — Shogun Showdown en PS Vita (23-12-2026)

Leyenda: **medido** = leído de los archivos del juego en el PC · ⚠️ = estimación, sin probar. Nada se ha ejecutado todavía en Vita3K ni en la consola.

## Copia
| Dato | Valor |
|---|---|
| Tienda | Steam, App ID 2084000, depot 2084001, manifest 4923084417728162651 |
| Versión / build | 1.0.2.1 / 20620547 |
| Tamaño | 206 archivos, 432.660.065 bytes (igual que el registro de Steam) |
| Señales de piratería | Ninguna: `steam_api64.dll` con firma válida de Valve, `UnityPlayer.dll` con firma válida de Unity, sin emuladores de Steam |

| Archivo | SHA-256 |
|---|---|
| `Managed/Assembly-CSharp.dll` | `5a8f16801410e4ad3e3d510443fdce2875110ce3c7e243f1ddc83d3294bce8f0` |
| `ShogunShowdown.exe` | `41ab5dda4b8d01ec1d031a2fa033761510f9001c8ac5924bbe702d4059abdefe` |
| `UnityPlayer.dll` | `1f5f3275b4b89093434735fefec851df5b901c5d38dab26d508a76396938f622` |
| `globalgamemanagers` | `eb060cba8bb6951435a0b57b0e72e8b8fa86f0b6ad3a7af7bf89c524b48915ab` |
| `resources.assets` | `5f3ccdc1987badf000df3ac431ef5b0c7013cd674c0651eb5d0caa034cce27c7` |
| `sharedassets2.assets` | `06a44fc03c0f8ffe142fbd22cfe4b073a8b069ba2509cdf16d762958e78268f5` |

Las 206 huellas están en `work/sha256_steam_20620547.txt` (local).

## Medido
| Tema | Dato |
|---|---|
| Motor | Unity 2021.3.43f1, Mono (el código se lee entero), dibujo 2D de URP |
| Código del juego | 7.288 métodos, 288 KB de instrucciones, ~45.000 líneas; más la librería de animación LeanTween (844 métodos) |
| Uso de Unity | ~263 funciones de UnityEngine, 50 de mandos, 31 de interfaz, 14 de texto. Sin física real en el código |
| Escenas | 6; la de combate tiene 6.689 objetos y usa un almacén de 27.379 |
| Texturas | 867 leídas (3 sin leer): 322 MiB sin comprimir, 80,5 MiB a 1 byte por píxel. El combate y lo común suman ~75 MiB |
| Letras | 16 de esos MiB son dos alfabetos para idiomas asiáticos |
| Efectos | Luces 2D, brillo (bloom), cambio de color por enemigo, máscaras, 196 sistemas de partículas en total |
| Por escenario | 14–31 luces, 32–137 imágenes, 1–15 grupos de partículas; el mapa, 232 imágenes y 28 luces |
| Escala | 32 píxeles por unidad |
| Audio | 150 sonidos Vorbis, 57,3 min, 66,2 MiB; descomprimido serían 577 MiB |
| Idiomas | 12 |

## Presupuesto en la Vita ⚠️
| Recurso | Previsto | Límite | Riesgo |
|---|---|---|---|
| RAM | 150–220 MiB | 381 MiB | Bajo |
| VRAM | 80–95 MiB con todo el combate cargado; menos cargando por zona | 112 MiB | Medio |
| CPU | Juego por turnos con poca lógica continua; el gasto estará en interfaz, animaciones y ordenar el dibujo | 16,7 ms (60) / 33,3 ms (30) | Medio |
| GPU | Las luces 2D y el brillo son lo más caro; se pueden calcular a menos resolución | 16,7 / 33,3 ms | **El más alto** |
| Audio | Música leída por trozos y descomprimida en otro núcleo | < 1 ms por frame | Bajo-medio |

## Rutas
| | A. Motor propio + lógica traducida automáticamente | B. Motor propio + la Vita interpreta el código original | C. Reescribir el juego a mano |
|---|---|---|---|
| Fidelidad | La mejor: las reglas son las originales | Igual que A | Depende de no equivocarse en ~45.000 líneas |
| Velocidad | La mejor | Bastante más lenta ⚠️ | Buena |
| Publicable | Motor sí; la lógica la genera cada jugador en su PC | Un solo VPK, sin PC | Dudoso: está escrito siguiendo el código original |
| Riesgo principal | Imitar bien las piezas de Unity | Lo mismo, más la CPU | Tiempo y errores de reglas |

**Recomendada: A.** B queda como posible añadido para publicar, porque usa el mismo motor.
**Revisión del 27-12-2026: ¿un solo VPK sin PC? Parece posible, sin demostrar.** El VPK llevaría solo el motor, y la propia Vita leería `Managed/*.dll` de la copia del usuario.
| Medida (en PC 🖥️) | Resultado | Qué significa |
|---|---|---|
| Parte del tiempo de lógica que es código del juego | 11 % (1.224 muestras, 6 partidas) | El resto es el motor, que ya va compilado y no se frena |
| Lógica con código sin optimizar, como el que haría la Vita | +23 % (mediana del cuadro), partida idéntica | Convertir a código nativo en la consola saldría barato |
| Tamaño para Vita | 3,2 MiB optimizado, 5,5 MiB sin optimizar | Cabe |
| Traductor actual en Python | 24 s y 282 MiB en PC | Así no cabe en la Vita: hay que rehacerlo en C++ y gastar menos memoria |

**Hecho el 27-12-2026 (pasos 1 y 2):** la máquina juega idéntico a la versión traducida en PC y en Vita3K; cifras en [ROADMAP.md](ROADMAP.md). Falta medir en la consola.

Ruta propuesta: 1) traductor en C++ que deja una lista de operaciones compacta en el primer arranque; 2) ejecutarla con un intérprete y exigir partidas idénticas a las de ahora en PC; 3) medir en la Vita; 4) si no llega, pasar esa lista a código ARM. Riesgos: la cantidad de trabajo, la memoria al traducir y que el procesador de la Vita se frene más que el del PC.

Ejecutar el Unity original no es posible: Unity 2021 no tiene versión para Vita y el programa es para PC de 64 bits.
La opción de usar el Mono de Sony (VitaMonoLoader) se descarta: es de la época de Unity 2018, está sin terminar y necesita archivos de Sony/Unity que no se pueden repartir.

## Ruta de dibujo
**vitaGL.** El juego es 2D con pocos efectos; vitaGL es la opción con más uso en los ports anteriores y se mantiene al día (último cambio: 18-12-2026).
- vkvita: el juego no usa Vulkan, y su licencia GPL-3.0 condicionaría la publicación.
- sceGxm directo: solo para las luces, y solo si las medidas demuestran que hace falta.

## Documentación consultada (23-12-2026)
- [vitaGL](https://github.com/Rinnegatamante/vitaGL): necesita `libshacccg.suprx`; tiene comprimido de texturas y caché de efectos. Aviso abierto: los mipmaps de tamaños irregulares fallan; el juego no usa mipmaps.
- [vkvita](https://github.com/DrDecki/vkvita), [psp2-tooling](https://github.com/Grarak/psp2-tooling) (solo Linux y pensado para consolas de desarrollo: no hace falta), [DMR](https://github.com/GrapheneCt/DMR) (hasta 381 MiB), [CapUnlocker](https://github.com/GrapheneCt/CapUnlocker) (cuarto núcleo), [VitaMonoLoader](https://github.com/GrapheneCt/VitaMonoLoader).
- Wiki de Vita: no consultada; las cifras de hardware salen de `HARDWARE_VITA.md` de VitaComun.

## Publicación
- **Público:** motor, herramientas y un convertidor que cada jugador usa con su propia copia.
- **Privado:** el VPK con la lógica traducida, el código leído y todos los datos.
