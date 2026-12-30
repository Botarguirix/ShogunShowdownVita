# Shogun Showdown PS Vita — Roadmap

Leyenda: ✅ visto en la Vita · 🖥️ solo en PC (incluye Vita3K) · ⬜ pendiente · ⚠️ estimación.

## Decisiones del usuario
| Decisión | Estado |
|---|---|
| Ruta A (motor propio + lógica traducida), ver [VIABILIDAD.md](VIABILIDAD.md) | Decidido (23-12-2026) |
| 30 FPS fijos (antes 60) | Decidido (29-12-2026). ✅ en la 79 la traducida aguanta 29,9 de mediana, con bajones a 24-29 |
| Relojes 500/222 MHz | Decidido (los sube el usuario) |
| Primero al 100 % en Vita3K, con carpeta propia | Decidido |

## Fases
| # | Hito | Se da por hecho cuando… | Estado |
|---|---|---|---|
| H0 | Viabilidad: copia legal, medidas, ruta | Informe entregado | 🖥️ |
| H1 | Vita3K propio en `work/vita3k` y programa mínimo | Se ve una imagen de prueba en ese Vita3K | 🖥️ |
| H2 | Leer los archivos originales del juego | Se dibuja la pantalla de título con sus imágenes, letras y música | ✅ portada en la Vita con sus imágenes, letras y movimiento. El sonido se genera sin errores, pero nadie lo ha escuchado |
| H3 | Traductor de la lógica | Todos los métodos del juego se traducen y arrancan sin errores | 🖥️ juego entero traducido; 0 excepciones en partidas normales automáticas. En la Vita, 0 excepciones en los minutos probados |
| H4 | Menús, opciones y controles de Vita | Se navega todo el menú con botones | 🖥️ todas las páginas, también Teclado, Mouse y Borrar partida (25-12-2026). Cambiar una tecla solo se puede cancelar (START o círculo): la Vita no tiene teclado. ✅ en la Vita solo se han visto la portada y los dibujos de los botones |
| H5 | Primer combate | Se gana una sala completa, con las mismas reglas que en PC | 🖥️ combates completos hasta los jefes. ✅ tutorial visto en la Vita |
| H6 | Primera prueba en la consola | Captura del combate y primeras cifras reales | ✅ hecho el 24-12-2026 en una PCH-2000 (cifras abajo) |
| H7 | Partida completa | Mapa, tiendas, campamento, jefes y final | ✅ día 1 completo hasta el Shogun en la Vita, jugado por la máquina (28-12-2026). 🖥️ mapa, tiendas, campamento, jefes, Shogun, final y jefe secreto |
| H8 | Todo el contenido | Todos los héroes, losetas, enemigos, desbloqueos, idiomas y guardado | 🖥️ 5 héroes, días 1 y 7, desbloqueos y guardado; las 42 losetas del héroe usadas; aparecen los 22 enemigos normales y los 15 jefes, y atacan todos menos Barricade, Dummy, Thorns y CorruptedProgeny, a los que no se ha visto atacar (25-12-2026, en PC). Sin comprobar una a una las habilidades |
| H9 | Luces, brillo y partículas como el original | Comparación lado a lado con el PC | 🖥️ luces, brillo, color y partículas. En la Vita el brillo se calcula con menos muestras (ver abajo) |
| H10 | 100 % en Vita3K | Lista completa de pruebas sin fallos | 🖥️ casi: el repaso de losetas, enemigos y jefes se ha hecho en PC; en Vita3K, portada, Teclado, tutorial, combates y un jefe (Iwao) |
| H11 | Rendimiento y límites en la consola | FPS fijos, RAM, VRAM y audio dentro de límite en las zonas pesadas | ⬜ en curso: 34 FPS en el tutorial con relojes de fábrica; la 00.09 va a 34-44 FPS con relojes de fábrica y el sonido ya cumple; falta medir a 500/222 |
| H12 | Publicación | VPK público sin nada del juego y convertidor probado en limpio | 🖥️ convertidor probado en limpio y paquete público preparado; sin publicar. El VPK «máquina» ya no lleva nada del juego; falta probarlo en la consola antes de publicarlo |

H6 se adelanta a H10 a propósito: Vita3K no sirve para medir la velocidad real, y conviene saber pronto si las luces caben.

## En la Vita (24-12-2026, PCH-2000)
Relojes de fábrica: CPU 333, bus 222, GPU 111 MHz. **A 500/222 aún no se ha medido.** El juego no cambia los relojes.
| Versión | Portada | Tutorial | Qué limitaba |
|---|---|---|---|
| 00.06 inicial | 17 FPS | sin medir | `[GPU-bound]` efectos de brillo y color a pantalla completa |
| 00.06 con el dibujo nuevo | 44 FPS | 34 FPS | `[GPU-bound]` a 111 MHz; el procesador usa 4-6 ms en la portada y 13-15 ms en el tutorial |
| 00.07 | sin medir | sin medir | Compilada y probada solo en Vita3K |
| 00.08 (25-12-2026, PCH-1010) | 44 FPS | sin medir; combates y jefe Daisuke 34-42 FPS, tienda 32, mapa 24-29 | Portada `[GPU-bound]` a 111 MHz (procesador 3,7 ms). Mapa `[CPU-bound]` y también `[GPU-bound]`: 18-25 ms de procesador. Combate: 12-23 ms de procesador y además espera a la gráfica |

**00.08 con relojes de fábrica (333/222/111):** 0 excepciones; montón hasta 65 MiB; memoria gráfica de vitaGL 91 de 96 MiB en uso, sin llenarse (el total de la consola no se ha medido); núcleos 50-84 / 10-18 / 2-3 / 14-26 %. Tirones: 5,2 s al entrar en la partida (antes 26 s) y picos de 0,1-0,3 s al cambiar de sala. **Sonido 1,34 ms en la portada y 1,4-3,2 en partida: sigue sin cumplir** el límite de 1 ms. Primer arranque: 20 s hasta la portada (preparar gráficos y cargar).

- **Lógica del juego:** 0,8-1 ms por cuadro en la portada y 4-5 ms en el tutorial.
- **Espera al entrar en la partida (00.06): 26 s**, y la memoria gráfica llena (0 MiB libres). Causa: 240 MiB de imágenes sin comprimir. En la 00.07 van con paleta de colores, sin pérdida (865 imágenes; 815 comprobadas, idénticas; las 50 de letras, solo a la vista): unos 75 MiB si se cargaran todas (calculado). Falta medirlo en la consola.
- **Primer arranque:** 11 s preparando gráficos. La 00.07 los guarda hechos; en Vita3K el arranque siguiente baja de 7,0 a 1,6 s.
- **Sonido (00.06):** de 1,4 ms por cuadro en la portada a 3,3 en el tutorial, a 333 MHz: **no cumple** el límite de 1 ms. La 00.07 guarda en memoria los efectos cortos ya descodificados (hasta 10 MiB; `tools/prueba_audio.cpp` comprueba que suenan igual). Falta medirla. Va en el núcleo 1.
- **Pendiente en la consola:** medir la 00.09 a 500/222 (ya instalada en la PCH-1010 con su `texturas.bin`; el de la PCH-2000 es de una versión anterior y le faltan las letras), jugar una partida completa y escuchar el sonido.

## Prueba de la 00.12 y la 00.13 en la consola (27-12-2026, PCH-1010) ✅
- **L y R:** la lectura normal de botones no recibía los L y R que manda el agente desde el PC (los demás sí); la lectura ampliada sí. La 00.13 lee las dos. No está comprobado si los L y R físicos fallaban en la 00.12: los otros ports usan la lectura normal, así que lo probable es que solo fallara la herramienta.
- **Recortes de MODS, mismo combate parado:** 36,9 FPS con todo original y 51,3 con partículas en «Menos» y estelas, resplandor y bordes oscuros quitados. `[GPU-bound]` a 111 MHz en los dos casos.
- **Letra pequeña:** en combate, el panel de ayuda y los letreros de abajo a la derecha se leen con esfuerzo en la captura; falta juzgarlo en la pantalla.
- **Sin comprobar:** 500/222, partida completa, cómo suena, «Antigua» y B en la consola, y la palanca derecha con el táctil apagado.

## Todo desde el VPK (00.14, 27-12-2026): la lógica ✅ en la consola; preparar sonido e imágenes, solo 🖥️
Pedido del usuario: usar los archivos originales directamente, sin preparar nada en el PC. Sigue la guía 24 de VitaComun4Claude.
| Parte | Estado |
|---|---|
| Sonido e imágenes | 🖥️ La Vita los prepara la primera vez (`src/prepara/`, `src/vita/primera_vez.cpp`). En Vita3K, con la copia de Steam tal cual: 6,6 s y resultado idéntico al del PC (865 imágenes y todas las cabeceras); después arranca hasta la portada. Usa 34 MiB como máximo (medido en PC). En la consola tardará más: sin medir |
| Si falta un archivo o es de otra versión | 🖥️ Dice cuál y dónde copiarlo |
| Lógica del juego | 🖥️ La Vita la lee de `Managed/*.dll` de la copia del usuario (`src/vm`, versión «máquina»). El VPK pesa 1,7 MB y no lleva código del juego. Detalle abajo |

### La lógica, leída por la propia consola (27-12-2026) ✅ vista en la Vita (PCH-1010), solo combates del primer día
Se compila con `bash tools/compila.sh vmvita` (`build/vita_vm/shogun.vpk`). La versión traducida sigue igual y se mantiene como referencia.
| Comprobación | Resultado |
|---|---|
| Cálculos contra el juego original | 50 funciones, 3.120 casos: idénticos bit a bit |
| Ensayo propio contra .NET (errores, listas, textos, avisos, corrutinas) | 43 casos con 7 valores: 301 de 301 iguales |
| 4 partidas automáticas en PC (75 s cada una) contra la versión traducida | 120 fotos y todo el sonido idénticos |
| Una partida en Vita3K contra la versión traducida | 6 fotos idénticas, 0 errores |
| Si faltan las librerías | Lo dice en pantalla con el nombre del archivo |
| Memoria | unos 24 MiB más que la traducida (montón 95-100 frente a 71-76 MiB en Vita3K); 12,2 MiB son las librerías |
| Velocidad de la lógica | alrededor de un 50 % más lenta (Vita3K, medido con el PC: normalmente 1,4-3,4 ms frente a 0,9-2,2). `[CPU-bound]`. En la consola, abajo |

Misma partida automática en la consola (PCH-1010, 333/222/111, de fábrica), con los datos ya preparados; medianas entre los segundos 7 y 53:
| | Traducida (1 vez) | Máquina (la vuelta larga de 3) |
|---|---|---|
| FPS: mediana y peor tramo | 40 y 24 | 36 y 19 |
| Lógica por cuadro | 6,2 ms | 10,0 ms |
| Tirón más largo ya en juego | 1,2 s | 2,4 s (prepara funciones la primera vez) |
| Portada lista / partida lista | 6,8 s / 18,5 s | 10,3 s / 24,5 s |
| Montón del juego | 75 MiB | 100 MiB |
| VRAM libre de vitaGL | 4,6 MiB | 4,5 MiB |
| Sonido por cuadro | hasta 0,21 ms: cumple | hasta 0,22 ms: cumple; picos sueltos en combate de 1,6 a 9 ms |
| Núcleos 0/1/2/3 | 41-71 / 3-4 / 6-7 / 14-25 % | 45-92 / 3-4 / 6-7 / 13-26 % |
| Errores | 0 | 0 |

`[CPU-bound]`: casi todo en el núcleo 0. Ninguna de las dos llega a 60 FPS.

**Sin explicar:** la foto del cuadro 1200 es idéntica en las dos; la del 2400 muestra el mismo combate con la animación desfasada unos instantes. La máquina repetida tampoco coincide del todo consigo misma (0,01 %). En Vita3K y en PC sí son idénticas. No es el ritmo del sonido: en PC, con `RITMO=40`, las 120 fotos salen iguales.

Falta: medirla a 500/222, el resto de menús, héroes y jefes con esta versión y, si no llega, pasar la lista de operaciones a código ARM.

### Dibujo en otro núcleo: medido, no mejora (29-12-2026)
Mandar el cuadro a la gráfica va ahora en el núcleo 1 (`src/vita/main_vita.cpp`, `pintaPrepara` y `pintaCuadro`): mientras tanto, el principal hace la lógica del siguiente. Armar el cuadro sigue en el principal. Añade hasta un cuadro de retraso entre pulsar y verlo. En Vita3K, las dos versiones dan 4 fotos idénticas a las de antes (`opciones.txt` con `unhilo`). 
✅ Medido en la Vita 79, traducida, relojes de fábrica, la misma partida 3 veces de cada forma (capturas correctas, 0 errores):
| | Aparte | En el principal |
|---|---|---|
| FPS: mediana y peor tramo | 40,5 y 32 | 40,6 y 36 |
| Trabajo del principal por cuadro | 12 ms | 12 ms |
| Espera a la gráfica al entregar | 21 ms (en el núcleo 1) | 10 ms |
| Núcleos 0/1 | 38-42 / 13-14 % | 50-57 / 4 % |
| Montón / sonido medio | 76 MiB / hasta 0,2 ms | igual |

`[GPU-bound]`: el procesador ya cabe en 16,7 ms; manda la gráfica a 111 MHz. No gana nada y añade retraso: **quitado** el 29-12.

### 30 FPS fijos 🖥️ (29-12-2026)
Dos pasos de lógica de 1/60 por cuadro dibujado y un cuadro cada dos refrescos (`src/vita/main_vita.cpp`). Las fotos y los botones de prueba cuentan pasos, igual que en PC. En Vita3K, las dos versiones van a 30,0 salvo en las cargas. Visto: un letrero que entra deslizándose deja un rastro del resplandor, porque este se calcula un cuadro sí y otro no. 

✅ Vita 79, traducida, relojes de fábrica, una partida de cada (segundos 7 a 293 de juego); `halos` en `opciones.txt` calcula los dos resplandores en cada cuadro:
| | Sin `halos` | Con `halos` |
|---|---|---|
| FPS: mediana / peor tramo / tramos < 29 | 29,9 / 25 / 13 de 58 | 29,8 / 24 / 14 de 59 |
| Montón (la de `halos` duró más) / VRAM libre | 81 / 4,5 MiB | 87 / 3,9 MiB |
| Sonido: media y pico | 0,17 y 0,45 ms | 0,22 y 0,37 ms |
| Núcleos 0/1/2/3 | 65/4/9/20 % | 89/5/10/25 % |

El rastro no se ha podido ver en la consola (la captura salió sin el letrero). La «máquina», medida después (29-12): **no llega a 30** (mediana 27,3; `[CPU-bound]`).

**De serie 🖥️ (29-12):** los dos resplandores se calculan en cada cuadro y antes de usarlos, así que salen sin retraso (`pintaCuadro`; ya no existe `halos`). En Vita3K desaparece el rastro y las fotos se parecen mucho más a las del PC (píxeles distintos: 29 % → 3,4 %, 8,7 % → 1,4 %). ✅ Visto en la 79 (29-12, 13:28): «LA ERRANTE» entra sin rastro; partida larga 29,8 FPS de mediana (peor 24,6; 11 de 55 tramos < 29), montón 70-82 MiB, VRAM libre 4,5 MiB, sonido 0,31 ms de media como mucho con picos sueltos de 5,7-6,2 ms (**fuera del límite**), núcleos hasta 96/5/11/27 %.

### Traducida frente a «máquina», con los cambios del 29-12 ✅ medido en la consola (PCH-2000, la 79)
Relojes de fábrica (333/222/111). Misma partida automática, 3 veces cada una; combates del principio (segundos 7 a 53 de juego). En PC las dos dan 120 fotos y sonido idénticos (4 partidas). Sin capturas de pantalla.
| | Traducida | Máquina |
|---|---|---|
| FPS: mediana y peor tramo | 40,7 y 37 | 38,3 y 33 |
| Lógica por cuadro | 6,1 ms | 8,7 ms |
| Tirón más largo ya en juego | 0,74 s | 1,27 s |
| Última carga del arranque | 18,2 s | 22,1 s |
| Montón del juego | 70-72 MiB | 96-101 MiB |
| VRAM libre de vitaGL (de 112 MiB) | 4,6 MiB | 4,6 MiB |
| Sonido por cuadro: media y pico | 0,11-0,23 y 0,66 ms: cumple | 0,10-0,20 y 1,70 ms (un pico fuera de límite) |
| Núcleos 0/1/2/3 | 51-76 / 4 / 7-10 / 19-31 % | 63-81 / 3-4 / 7-10 / 19-40 % |
| Errores | 0 | 0 |

El total de RAM no se ha medido. Ninguna llega a 60 FPS.

### Tirones de la primera vez (28-12-2026) ✅ medido en la consola (PCH-2000, la 79)
Relojes de fábrica (333/222/111). Misma partida automática, con los gráficos ya guardados, una vez cada versión:
| Tramo | 1.0.2 | Nueva |
|---|---|---|
| Entrar en la partida: cuadro más largo / lógica | 7,3 / 3,6 s | 6,6 / 2,9 s |
| Primera sala tras entrar | 2,4 s | 2,2 s |
| Salas siguientes, cuadro más largo de 5 tramos | 222, 183, 78, 248, 82 ms | 193, 147, 68, 138, 80 ms |
| Montón | 94,8 MiB | 96,4 MiB |

Mejora, pero menos que en Vita3K. Lo que queda, medido en PC (`shogun_perf.exe`, compilado con `-DVMPERF`, y `TIEMPOS=12`):
- Al entrar, el segundo cuadro lento es sobre todo TextMeshPro rellenando las tablas de letras de reserva (19.700 caracteres).
- En juego, muchos salen de crear y colocar los textos de los recuadros (`InfoBox`, `GenerateTextMesh`, `LayoutRebuilder`).

**Partida completa ✅:** el jugador automático (`bot100001`) hizo el día 1 entero hasta el Shogun y desbloqueó el día 2: unos 16 minutos, 0 errores. Mediana 35 FPS (peor tramo de 5 s: 18); procesador 19,4 ms por cuadro; tirón típico de cada tramo 124 ms, el peor de 1,08 s en la zona del Shogun; sonido 0,1-0,3 ms de media (pico suelto de 2 ms); núcleos 73/4/7/19 % de mediana (máximo 98/5/11/38).
**Memoria total, primera medida:** USER_RW 343,6 MiB más PHYCONT 24 MiB = 367,6 (límite 381: cumple). Es lo reservado, no cambió en toda la partida; el montón dentro llegó a 113,9 y bajó a 104. VRAM reservada: los 112 MiB enteros, porque vitaGL la toma toda; dentro le quedan 3,9-4,7 MiB libres.

Comparación anterior en Vita3K:
La máquina prepara cada función la primera vez que se usa. Ahora `recursos/funciones.txt` lleva las 8.510 que se usaron en 10 partidas automáticas y los menús (solo números de fila de las librerías, sin nombres de métodos ni código), y se preparan en los huecos libres de cada cuadro. Las que falten se apuntan en `graficos/funciones.txt` para la siguiente vez.
| Misma partida en Vita3K (tiempos del PC, solo valen para comparar) | 1.0.2 (1 vez) | Ahora (2 veces) |
|---|---|---|
| Lógica: cuadro más largo de cada tramo de 5 s en juego | 128-213 ms | 13-61 ms |
| Al entrar en la partida | 1.863 ms | 914 y 1.210 ms |
| Montón del juego | 92-98 MiB | 95 MiB (medido en una compilación intermedia) |

- En PC, 4 partidas que no se usaron para hacer la lista: 120 fotos y sonido idénticos a la 1.0.2, 0 excepciones. En Vita3K, 4 fotos idénticas.
- Una compilación intermedia se quedó 30 s parada una vez en Vita3K, en plena partida. No se ha repetido en 2 partidas iguales con la definitiva. Causa sin confirmar.
- `[CPU-bound]`: en la consola, preparar cuesta unos 0,4 ms por función. Si se entra en la partida nada más ver la portada, quedará parte por preparar.

### Letras y textos de los recuadros (28-12-2026) medido en la Vita 79 (PCH-2000, 333/222/111)
Tres cambios en `src/vm`: las tablas con números como clave se buscan y rellenan de un paso, las funciones muy pequeñas se copian dentro de quien las llama, y los textos se comparan de un paso.
| Medida (tiempos del PC, solo valen para comparar) | Antes (2 veces) | Ahora |
|---|---|---|
| PC: entrar en la partida, primer cuadro largo | 146 y 136 ms | 134 y 113 ms (2 veces) |
| PC: segundo cuadro largo, el de las tablas de letras | 63 y 68 ms | 40 y 38 ms (2 veces) |
| Vita3K: lógica al entrar en la partida | 914 y 1.210 ms | 800 ms (1 vez) |
| Vita3K: lógica, cuadro más largo de cada 5 s en juego | 13-61 ms | 8-45 ms (1 vez) |
| Lista de operaciones en memoria | 2,2 MiB | 3,9 MiB |

| **Vita 79:** lógica del arranque | 4.616 ms | 3.259 ms |
| **Vita 79:** lógica al entrar en la partida (cuadro más largo) | 2.868 ms | 2.809 ms |
| **Vita 79:** lógica del cuadro siguiente, el de las tablas de letras | 2.137 ms | 1.277 ms |
| **Vita 79:** lógica media por cuadro en juego | 6,1-11,0 ms | 5,9-11,9 ms |

- En la Vita, la segunda partida (1 vez, 62 s). En juego los tirones son parecidos (66-179 ms antes, 48-163 ahora). Montón 97,6 MiB; sonido 0,11-0,19 ms de media (pico 6,9 al cargar); núcleos 63-80/4/7/19-47 %.
- **Fallo abierto:** la primera partida en la Vita se quedó **28 s parada** al entrar (lógica 28.190 ms, 1.068 trozos de música tarde). La segunda, no. El principal estaba ocupado al 99 % y el ayudante del sonido, atascado. Sospecha sin confirmar: la tarjeta tardó en guardar la partida, porque ese cuadro guarda.
- Descartado en Vita3K con la versión vigilante (16 partidas): pedir memoria no se atasca. Los parones de allí (1-6 s) coinciden con el PC cargado por otras sesiones: todo sale 2-3 veces más lento a la vez.
- 29-12, en la 79: 7 partidas de 45 s sin el arreglo del guardado y 7 con él, sin parón (las cargas largas del arranque, de 4-8 s, sí salen).

### Guardar sin parar el juego (28-12-2026) 🖥️ sin ver en la consola
`src/rt/guardado.cpp`: las partidas y el registro los escribe un hilo aparte (núcleo 2), en orden y con archivo intermedio. Leer algo pendiente devuelve lo último guardado. Si se cierra el juego de golpe mientras la tarjeta está atascada, se pierde lo que quede en cola.
- PC con tarjeta lenta fingida (`TARJETA=3000`): 2 partidas idénticas a la versión anterior (46 fotos, sonido y archivos guardados). Menús con `TARJETA=400`: 0 excepciones y el borrado deja 0 archivos.
- Vita3K: 2 partidas. En una, la foto 400 (portada) salió con otro resplandor, con el PC muy cargado; en la repetición, idéntica. Sin explicar.

- 8 partidas en PC contra la versión anterior: 212 fotos y todo el sonido idénticos. La única excepción sale igual en las dos (la del salto de jefe en jefe). 4 fotos idénticas en Vita3K. Menús: 0 excepciones.
- `[CPU-bound]`: lo que queda al entrar es sobre todo crear objetos y leer recursos; en los recuadros, colocar las letras una a una. Guardar la partida cuesta 2 ms en el PC; en la consola, sin medir.

### Fallo corregido en el traductor (27-12-2026)
Si una clase repite el nombre de un campo de su clase madre, la limpieza de memoria miraba dos veces uno y olvidaba el otro: podía borrar algo en uso. Afectaba a 29 clases (jefes, enemigos, tutoriales y letras). Lo descubrió la comparación con la máquina. Arreglado; 4 partidas idénticas antes y después. **La 00.13 y anteriores llevan el fallo**; no consta ningún cierre causado por él.

## Mapa y sonido (00.09, 25-12-2026) ✅ medido en la consola (PCH-1010)
Mismo recorrido automático que la 00.08, relojes de fábrica (333/222/111), una partida por versión. 0 excepciones. A 500/222 sigue sin medirse. Nadie ha escuchado el sonido.
| Zona | 00.08 | 00.09 |
|---|---|---|
| Mapa | 24-25 FPS, procesador 24,5 ms | 41 FPS, 16,9 ms `[CPU-bound]` hilo principal |
| Campamento | 41 FPS, 16,5 ms | 40 FPS, 12,9 ms `[GPU-bound]` a 111 MHz |
| Jefe Daisuke | 34-37 FPS, 16-23 ms | 36-38 FPS, 12,6-16,8 ms `[GPU-bound]` a 111 MHz |
| Portada | 44 FPS, 3,7 ms | 44 FPS, 3,4 ms `[GPU-bound]` a 111 MHz |
| Sonido por cuadro (medio) | 1,3-3,2 ms | 0,09-0,19 ms: **cumple** (peor pico 1,03 ms; antes 96) |

- El ayudante usa 0,8-1,1 ms por cuadro en el núcleo 2; los primeros 8 s tras la portada prepara los efectos y lo ocupa hasta el 92 %. Música tarde: 0 veces.
- Coste: el montón sube de 61 a 76 MiB por los efectos ya preparados. Entrar en la partida sigue dando un tirón de unos 5,7 s.
- **Mapa:** con el mapa abierto se seguía pintando entera la sala de detrás. Ahora se quita lo que tapa una imagen opaca (`quitaTapado` en `src/dibujo/cuadro.cpp`): superficie del juego por cuadro de 1,90 a 0,64 millones de puntos, y de 1.407 a 882 vértices.
- **Procesador:** lo que cae fuera de la pantalla se descarta antes de calcularlo; cada vértice de los letreros se calcula una vez; solo se recoloca lo que se movió; el orden de pintado se decide con un número. Vale para todo el juego, no solo el mapa.
- **Sonido:** un hilo ayudante en el núcleo 2 descodifica la música por delante (0,28 s) y deja listos los efectos cortos (hasta 24 MiB); el hilo del sonido solo suma. Transformada de Vorbis propia con NEON (`src/audio/cuentas.cpp`), 2,5-5 veces más rápida que la de libvorbis en PC.
- **Comprobado en PC:** misma partida antes y después, 248 imágenes: diferencia máxima 1 de 255 en unos pocos puntos (redondeo). Sonido de las partidas: diferencia máxima 2 de 32767, inaudible; con el ayudante, 12 sonidos enteros con la misma diferencia máxima.
- **Sustitutos sin copiar código (después de la 00.09 instalada en la consola):** `Juego.cs` llama ahora a los métodos del juego en vez de reescribirlos. En PC, 116 fotos idénticas a las de antes. Esta compilación no se ha instalado en la consola.
- 11 recorridos de menú, 0 excepciones.
- **En Vita3K:** campamento, mapa, combate y un jefe, sin errores nuevos; la música nunca llegó tarde. Sus tiempos son los del PC y no valen.
- El registro dice ahora qué limita en cada medida (`limite: [CPU-bound]`...) y cuánto usa el ayudante.

## Qué nos falta según VitaComun4Claude (revisado el 27-12-2026)
Versión de GitHub `b42a5b04`, más las guías que solo están en la copia local (logros, recorrido de salas, reglas de MODS y táctil).

| Qué pide | Estado |
|---|---|
| Controles y dibujos con los botones de la Vita, sin L2/R2/L3/R3 | ✅ vistos en la consola con la 00.13 (reparto «Por defecto»); «Antigua» y B, 🖥️ |
| MODS: 15 fuentes, las 4 del sistema y la original | 🖥️ hecho en la 00.10; las 4 del sistema solo se podrán ver en la Vita |
| MODS: recortes de efectos con «Original» | 🖥️ hechos; falta medir en la Vita cuánto ayudan |
| Logros con imagen, lista y aviso | 🖥️ ya los trae el juego: sus 36 misiones son los logros de Steam. Se guardan en la partida y se ven con su dibujo en Archivo › Misiones. El aviso al completar una sale del propio juego; sin ver todavía en el port |
| MODS con el aspecto del juego y abierto también desde el título y la pausa | ⬜ a medias: se abre con SELECT + START en cualquier momento, con aspecto propio |
| MODS: trucos, ir a una zona, color de letra, ritmo (Automático / 60 / 45 / 30) | ⬜ |
| Táctil en menús y combate; panel trasero si aporta | ⬜ tocar solo enseña información |
| Dos VPK: el de jugar y el de pruebas (guía 29) | ✅ instalados en la consola con la 00.15 |
| Zip personal para otra Vita en cada versión (guía 25) | 🖥️ `tools/zip_vita.py` |
| Pantalla de carga con imagen elegida por el usuario, barra y versión del juego (guía 26) | ✅ 00.15 |
| `docs/CHECKPOINT.md` para retomar el trabajo (guía 28) | hecho |
| Recorrido de todas las salas con foto y medida, y pulsaciones al azar | ⬜ a medias: el jugador automático juega partidas en PC; falta recorrer todas las salas y `docs/SALAS.md` |
| Imagen de controles para el README | ⬜ hay tabla, no imagen |
| 60 FPS; medir a 500/222 y el total de RAM y VRAM | ⬜ 34-44 FPS con los relojes de fábrica |
| Usar los 4 núcleos | ⬜ a medias: el juego en el 0, sonido en el 1 y ayudante en el 2. Pintar desde otro núcleo ayudó a otros ports que limitaba el procesador |
| Partida completa y sesión de una hora en la consola | ✅ partida completa del día 1 (automática, 16 min); ⬜ una hora seguida |
| GIF para comprobar el movimiento; hilo vigilante si se cuelga | ⬜ |
| Jugar en red local (guía 27) | no aplica: es de un jugador |

## Menú MODS (00.10, 25-12-2026) 🖥️ sin probar en la consola
- Se abre con SELECT + START. No se usa L+R+SELECT, como en otros ports, porque aquí L y R mueven al personaje y gastan turno. El toque corto de SELECT (mapa) llega ahora al soltarlo; mantenido, a los 0,2 s.
- 20 opciones de fuente: original, 4 de la consola y 15 incluidas. Las 15 vistas en PC con acentos, ñ, ¿ y ¡; dos de ellas también en Vita3K. Ruso, japonés, chino y coreano probados con una.
- **Con todo en «Original», nada cambia:** 2 partidas automáticas de 45 s en PC, 36 fotos y el sonido idénticos a la versión anterior.
- **Con todos los recortes puestos, la partida es la misma:** en esas 2 partidas, sonido y cuentas idénticos; solo cambia la imagen.
- En combate, abrir y cerrar el mapa con SELECT da lo mismo que antes.
- Las partículas y estelas recortadas se siguen calculando (si no, cambiaría la partida); lo que se ahorra es dibujarlas.

## Cómo se pinta en la Vita
- Cada cambio de lámina cuesta unos 0,7 ms a 111 MHz aunque sea diminuta: por eso hay pocas.
- El fondo lleva sus dos ajustes de color a 480x270; solo los letreros se ajustan a 960x544.
- Los halos se calculan uno en cada cuadro (llegan con uno o dos de retraso) y con 9 muestras en vez de 25. La suma del halo se hace en gamma 2. Son aproximaciones: a la vista igual, no idénticas píxel a píxel.
- `opciones.txt` en la carpeta de datos: `medir` (tiempo de cada etapa) y `banco` (coste de cada operación). Borrarlo al acabar.

## Botones
- Todas las acciones se hacen con lo que tiene la Vita (00.11, 27-12-2026; «Por defecto» ✅ probado en la consola con la 00.13, los otros dos repartos 🖥️). La tabla para el jugador está en el `README.md`.
- Reparto por defecto y B: L y R mueven; información, tocando la pantalla o con la palanca derecha arriba. El reparto B existe en el juego, pero su menú no lo ofrece.
- Reparto «Antigua»: coger ficha pasa del gatillo derecho a △ (mantener), y girarse queda en cruceta o palanca arriba; información, tocando o con L + R.
- Las ayudas muestran el control que toca, también al apagar el táctil en MODS. Pulsar la palanca derecha se ignora en los dos primeros: en el original es una función de pruebas que mata a los enemigos.
- SELECT: mapa. SELECT + START: menú MODS.
- Siguen en el menú, sin efecto en la Vita: Vibración, Teclado y Mouse.
- Los dibujos de botones son los de la Vita (00.12), hechos por el proyecto en `src/unity/botones.cpp`: △ ○ ✕ □ con sus colores, L y R alargados, palancas con aro, cruceta de cuatro brazos con el que se pulsa lleno, SEL y STA, pantalla tocada y L+R. En Opciones › Mando sale una Vita en vez del mando de PC, con cada letrero junto a su botón (`S_ButtonPrompt`).
- «Glifos» dice siempre «PS Vita» y no cambia. La primera vez se elige solo el mando.

## Público
- La lógica traducida lleva código derivado del juego, así que un VPK jugable es siempre personal. Lo que se puede compartir es `build/publico/ShogunShowdownVita-<versión>-convertidor.zip` (`tools/haz_publico.py`): motor, traductor, convertidor y arte propio.
- `tools/convierte.ps1` hace el VPK personal y la carpeta de datos desde la copia de Steam. Probado en una carpeta limpia de este PC (con las herramientas ya instaladas), no en otro PC.

## Traductor (medido en PC)
| Medida | Resultado |
|---|---|
| Arranque y título | 13.000 métodos traducidos, unos 1.570 del juego; 0 sin soporte |
| Juego entero (`tools/cobertura.sh`, 25-12-2026) | 30.617 métodos con librerías, 8.228 del juego; 0 sin soporte. La comprobación del C++ generado es del 23-12-2026; sin repetir tras los cambios |
| Lo que falta en el motor para el juego entero | 148 funciones de Unity/.NET sin hacer (eran 321) y 40 de .NET apartadas; lista en `build/gen_todo/informe.txt` |
| Cálculos contra el juego original | 50 funciones, 3.120 casos: idénticos bit a bit en PC (repetido el 25-12-2026). En Vita sin comprobar |
| Memoria | Con una limpieza forzada en cada cuadro, misma secuencia y misma imagen en 1.200 cuadros |

La limpieza de memoria se reparte entre cuadros: en Vita3K su peor cuadro bajó de unos 55 ms a 7 ms, sin perder refrescos. Hay que medirla en la consola. El paso de tiempo es fijo (1/60 s): si se pierde un refresco, el juego se retrasa en vez de saltar.

## Zonas que medir primero en la consola
`ShogunCastle_BossRoom` (89 imágenes, 22 luces, 15 grupos de partículas), `Camp_Room` (137 imágenes), `PortCity_Wave_9_Room` (19 luces) y el mapa (232 imágenes, 28 luces).

## Última build
| Fecha | VPK (SHA-256) | RAM pico | VRAM pico | Audio | Núcleos 0/1/2/3 | FPS | Relojes | Estado |
|---|---|---|---|---|---|---|---|---|
| 23-12-2026 | 00.01 (`089979654a72…b0339`) | sin medir | sin medir (Vita3K no da un dato fiable) | sin sonido aún | sin medir (solo se usa el 0) | 60,0 en Vita3K; 1,1–2,5 s de espera al arrancar | no aplica | 🖥️ título fijo, idéntico a la versión de PC |
| 23-12-2026 | 00.02 (`8A7662967C35…15261C`) | sin medir | sin medir (Vita3K no da un dato fiable) | sin sonido aún | sin medir (solo se usa el 0) | 60,0 en Vita3K; unos 1,2–1,4 s perdidos al arrancar | no aplica | 🖥️ título en movimiento; dos capturas (9,82 s y 32,02 s) idénticas a la versión de PC |
| 24-12-2026 | 00.03 (`6820ADDF32B4…663931`) | sin medir | sin medir (Vita3K no da un dato fiable) | sin sonido aún | sin medir (solo se usa el 0) | 60 en Vita3K en reposo; unos 2 s de carga al arrancar y un tirón al abrir opciones | no aplica | 🖥️ título y menú con letras, en español, manejado con los botones |
| 24-12-2026 | 00.06 con el dibujo nuevo | montón del juego hasta 84 MiB (el total no se ha medido) | llena al entrar en la partida: no cumple | 1,4 ms en la portada y hasta 3,3 en el tutorial: no cumple | 22-54 / 10-19 / 1-3 / 16-30 % | 44 portada, 34 tutorial | 333/222/111 (de fábrica) | ✅ vista en la Vita (PCH-2000): portada y tutorial; no llega a 60 |
| 24-12-2026 | 00.07 (`2C83418676BB…D62739`) | montón 51 MiB en Vita3K | sin medir en la consola | sin medir en la consola | sin medir | sin medir en la consola | no aplica | 🖥️ de la portada a los combates, sin errores; el Shogun y el final, con la misma versión antes del último cambio de sonido |
| 25-12-2026 | 00.08 (`C1009301D094…DEB47C9`) | montón 65 MiB (el total no se ha medido) | 91 MiB de vitaGL (el total no se ha medido) | 1,3-3,2 ms: no cumple | 50-84 / 10-18 / 2-3 / 14-26 % | 44 portada, 34-42 combate, 24-29 mapa | 333/222/111 (de fábrica) | ✅ vista en la Vita (PCH-1010): campamento, combate, Daisuke, tienda y cuevas; no llega a 60. 🖥️ portada, Teclado, tutorial, combates y un jefe en Vita3K, sin errores. Arregla «Restablecer» en Teclado y Mouse, el cambio de tecla con el mando, la velocidad de unas partículas del tutorial y un error del original con la mano vacía |
| 25-12-2026 | 00.09 (`0F09383987B9…52180C`) | montón 76 MiB (el total no se ha medido) | 91 MiB de vitaGL (el total no se ha medido) | 0,09-0,19 ms: cumple | 44-72 / 3-4 / 6-8 / 13-25 % | 44 portada, 41 mapa, 34-42 combate | 333/222/111 (de fábrica) | ✅ vista en la Vita (PCH-1010): portada, campamento, mapa, combate y Daisuke, sin errores; no llega a 60 |
| 25-12-2026 | 00.10 (`BE75BD7458A0…258071`) | sin medir | sin medir | sin medir en la consola | sin medir | sin medir en la consola | no aplica | 🖥️ menú MODS y recortes en la portada de Vita3K, sin errores |
| 27-12-2026 | 00.11 (`2156ED09C754…A8ED4E`) | montón 71 MiB en Vita3K | sin medir | sin medir en la consola | sin medir | sin medir en la consola | no aplica | 🖥️ controles adaptados: los tres repartos en PC y «Antigua» en un combate de Vita3K, sin errores; 2 partidas automáticas en PC idénticas a la 00.10 |
| 27-12-2026 | 00.12 (`F22D297782F5…D467F1`) | montón 74 MiB (el total no se ha medido) | 91,5 MiB de vitaGL (el total no se ha medido) | 0,06-0,20 ms de media (máx. 0,98): cumple | 37-72 / 3-4 / 5-7 / 13-32 % en juego | 44 portada, 40 campamento, 40-41 mapa, 39-42 tienda, 34-42 combate `[GPU-bound]` | 333/222/111 (de fábrica) | ✅ vista en la Vita (PCH-1010): Opciones › Mando, MODS con las 4 letras de la consola, mapa, combate, Daisuke e Iwao; 0 excepciones; no llega a 60. L y R no respondían a las pulsaciones enviadas desde el PC (ver 00.13) |
| 27-12-2026 | 00.13 (`9A6E97DD3EC6…8C2C90`) | como la 00.12 | como la 00.12 | sin medir aparte | sin medir aparte | 35-37 combate; 51 con los recortes de MODS | 333/222/111 (de fábrica) | ✅ vista en la Vita (PCH-1010), con pulsaciones enviadas desde el PC: L y R mueven, tocar da información, girarse, atacar, SELECT abre el mapa. Falta una persona con la consola en la mano |
| 27-12-2026 | 00.14 (`2E4A078D9B49…EE3A29`) | preparar los datos: 34 MiB en PC | sin medir | sin medir | sin medir | sin medir en la consola | no aplica | 🖥️ en Vita3K, con la copia de Steam tal cual: prepara los datos y llega a la portada; sin instalar en la consola |
| 27-12-2026 | 00.14 recompilada con el arreglo del traductor (`C88082FD7700…482AED`) | montón 76 MiB en Vita3K | sin medir | sin medir en la consola | sin medir | sin medir en la consola | no aplica | 🖥️ una partida automática de 69 s en Vita3K, 0 errores; sin instalar |
| 27-12-2026 | 00.14 «máquina» (`2FD14A3D5CB2…CD3130`) | montón 100 MiB en Vita3K | vitaGL deja 4,5 MiB libres | hasta 0,22 ms: cumple | 45-92 / 3-4 / 6-7 / 13-26 % | 36 combate | 333/222/111 (de fábrica) | ✅ combates del primer día en la Vita (PCH-1010), 0 errores; instalada |
| 28-12-2026 | 00.15 «máquina» de jugar (`9C24418CF2EC…5655EA`) | montón 95-101 MiB (el total no se ha medido) | vitaGL libre 4,5 MiB | 0,11-0,16 ms de media (máx. 0,57): cumple | 49-73 / 3-4 / 6-7 / 14-15 % en combate | 31-41 combate; portada a los 7 s de encender la gráfica | 333/222/111 (de fábrica) | ✅ vista en la Vita (PCH-1010): primera preparación con los archivos de Steam (85-86 s, datos correctos), pantalla de carga, portada y una partida corta sin errores. Las cifras son de la penúltima compilación, que solo se diferencia en la pantalla de carga |
| 28-12-2026 | 00.50 «máquina» de jugar (`15DBB868677B…5976C7`) | igual que la 00.15 | igual que la 00.15 | igual que la 00.15 | igual que la 00.15 | igual que la 00.15 | no aplica | ✅ arranca hasta la portada del juego desde la LiveArea, 44 FPS ahí, 0 errores (500/222 y partida, sin probar); es la última 00.15 con otro número de versión; arranca hasta la portada en Vita3K. Publicada como 0.5.0 |
| 28-12-2026 | posterior a la 1.0.2, aún con su número (`AC975AC5DF97…CA8AFF`) | 367,6 MiB reservados: cumple | 112 MiB reservados por vitaGL (3,9-4,7 libres dentro): justo en el límite | 0,1-0,3 ms de media: cumple | 73 / 4 / 7 / 19 % | 35 de mediana en la partida entera; 43 portada | 333/222/111 (de fábrica) | ✅ partida completa en la Vita (PCH-2000), 0 errores; no llega a 60; sin publicar |

## Cambios respecto al original
De fábrica, ninguno. En MODS se pueden quitar partículas (menos o ninguna), estelas, resplandor, bordes oscuros y rayos de luz; todos vuelven con «Original».

## Release pública: qué cumple de VitaComun4Claude (revisado el 27-12-2026)
Publicada: `v1.0.2` (28-12-2026), con el convertidor nuevo; el juego no cambia (🖥️). Antes, `v1.0.1` (28-12-2026), solo cambia el icono. Antes, `v1.0.0` (28-12-2026), pedida por el usuario con los límites de la 0.5.0 sin resolver (60 FPS, tirones, partida completa sin probar). Antes, `v0.5.0` (28-12-2026), con el VPK de jugar y el convertidor. Es el primer VPK público y la primera que no se marca como versión de prueba. La 00.14 y la 00.15 no se publicaron.
| Regla | Estado |
|---|---|
| 30: solo herramientas, nada del juego | ✅ cumple. Con la versión máquina se podrá adjuntar un VPK de 1,7 MB |
| 25: zip personal para otra Vita | 🖥️ `tools/zip_vita.py` lo hace (80 MiB); sin probar en otra Vita |
| 29: dos VPK | ✅ desde la 00.15: de jugar (`SHGN00001`) y de pruebas (`SHGN00002`), mismo programa. El de jugar no mira los archivos de prueba (comprobado dejándolos puestos) |
| 26: carga con imagen y versión | ✅ desde la 00.15, en todos los arranques (el aviso de otra versión, solo 🖥️); la versión se lee de los archivos y, si no vale, dice cuál es. La pantalla inicial de volumen e idioma no aplica: el juego de PC no abre con un menú de configuración |
| 28: `docs/CHECKPOINT.md` | hecho |
| Artes del usuario | 🖥️ en `recursos/arte`: icono, portada, LiveArea y carga (`tools/haz_livearea.py`). Carga y LiveArea, ✅ vistas en la consola (0.5.0, 28-12-2026); icono rehecho con `fondo` y `logo`, ✅ se lee entero (1.0.1); la portada, sin ver (dura muy poco) |
| 36: VPK público, herramienta adjunta y README (28-12-2026) | README al día. La release `v1.0.2` lleva el VPK sin nada del juego y el convertidor |
| 35: herramienta del VPK personal (28-12-2026) | 🖥️ comprueba la versión, admite imágenes propias (`imagenes/`), dice qué lleva el VPK y lo deja en `build/personal`. Ejecutada entera desde el zip (unos 25 min en este PC, con iconos de ejemplo); ese VPK no se ha probado en una Vita |
