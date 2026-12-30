# Checkpoint

**29-12-2026, mañana.** Se reescribe entero cada vez; lo terminado va a [ROADMAP](ROADMAP.md).

## Dónde quedó
- **Publicada:** `v1.0.2` en GitHub (VPK de jugar, SHA-256 `B49422B42522C7D730BD2B1352702A8C9A588CD11724F84A05A108C764D32DC8`, y convertidor).
- **Sin commit:** todo lo posterior (tirones de la primera vez, letras y recuadros más rápidos, guardado en un hilo aparte, vigilante de parones, arreglo de la versión traducida). Hay archivos nuevos sin añadir: mirar `git status`.
- **Consolas:** ninguna reservada (ni en `VitaTurnos` ni en la reserva local). Partidas del usuario repuestas.
  - 79: icono normal con una versión anterior a estos cambios; «Shogun PRUEBAS» con la **traducida** (no se deja desinstalar desde el PC, error 0xFFFEFFF2). No tiene `UnityPlayer.dll`: no hace falta mientras existan `cabeceras.bin` y `texturas.bin`.
  - 74 (la misma que la 67): sigue la 1.0.1.

## Probado
- En la Vita 79, relojes de fábrica: traducida 40,7 FPS y «máquina» 38,3 (tabla en ROADMAP). Ninguna llega a 60.
- En PC: las dos dan fotos y sonido idénticos. La traducida no compilaba desde el cambio del guardado; corregida el 29-12.
- Guardado en un hilo aparte: PC y Vita3K 🖥️; en la Vita ha corrido sin errores, pero no está demostrado que arregle el parón.

## Falta
- **Dibujo en el núcleo 1:** medido en la 79, no mejoraba; quitado. En «Shogun PRUEBAS» de la 79 quedó la traducida con ese cambio.
- **30 FPS fijos y letreros sin rastro:** ✅ en la 79 (traducida, 29-12): 29,8 de mediana, bajones a 25. Sin medir la «máquina». En «Shogun PRUEBAS» de la 79 queda esta versión; partida repuesta y consola libre (13:28).
- **Picos de sonido:** ✅ causa del pico grande (79, 29-12): el hilo del sonido tardaba 51-55 ms en **cerrar un sonido acabado** (2 de 2 partidas como antes). Con el ayudante cerrándolos: máximo 0,65 ms, sin picos (2 partidas, una cortada). El de 5,7 ms en juego no salió en ninguna de las 4.
- **Cierre aclarado y arreglado (29-12):** informe `build/tmp/paron79/fallo.psp2dmp` (lector `lee.py` al lado): hilo ayudante, acceso a memoria inválida al vaciar la lista de sonidos acabados. **Causa: `std::mutex` y los contadores de `shared_ptr` no hacían nada**: `pthread` se enlazaba sin `--whole-archive`, los símbolos quedaban débiles y libstdc++ creía que no había hilos. **Afecta también a la 1.0.2 publicada** (sonido). Puede explicar el parón de 28 s (sin confirmar). Arreglado en `CMakeLists.txt`; las dos versiones compilan y en Vita3K pasan (3 partidas traducida, 1 máquina). **Falta probarlo en la consola** (nada instalado) y volver a medir sonido y FPS.
- **Arreglo de cerrojos ✅ en la 79 (29-12, 17:16-17:33, traducida):** 6 de 6 partidas pasan, 0 errores; sonido máx. 0,77 ms, sin picos; 29,9 FPS de mediana (peor 27,5; 22 de 130 tramos < 29), igual que antes; montón 81 MiB, VRAM libre 4,5; núcleos máx. 88/5/79/46 %. Música tarde al arrancar, como antes. 
- **«Máquina» (pública) con el arreglo, 79, 29-12 18:20-18:40:** 6 de 6 pasan, 0 errores. **No llega a 30 FPS:** mediana 27,3, peor 14,4, 124 de 156 tramos < 29. `[CPU-bound]`: 29 ms por cuadro, 18 de lógica (~9 por paso, como antes del arreglo; a 30 FPS sin arreglo no se midió). Sonido máx. 1,25 ms (1 tramo de 168 sobre el límite); montón 103 MiB, VRAM libre 4,5; núcleos máx. 98/5/72/22 %.
- **1.0.3 publicada (29-12):** VPK `84d2fa7b7aaeac726037a09b649cec5c4f38d841225d1b4cfa16be2e55325ee7`, convertidor `93851c93ba3fe3a69a2a5417af9dfcd4eef69bae140a6c1048de26791fb32a29`. El VPK exacto no se ha instalado en consola (sí la misma compilación con el número anterior).
- En Vita3K las letras pequeñas de los contadores salen rotas (ya antes del arreglo); en la consola salen bien. Sin mirar.
- **Parón de 28 s:** 1 vez en la Vita; no ha vuelto en 16 partidas más (2 + 7 sin el arreglo, 7 con él). Causa sin confirmar. `build/tmp/caza79.sh` y `build/vita_vig2` / `vita_vig3`.
- **Que los 30 FPS aguanten en la consola** en las zonas pesadas; si no, abaratar la gráfica o medir a 500/222 (los sube el usuario).
- Medir la RAM total; capturas en consola de la traducida; repasar menús, héroes y jefes; que alguien escuche el sonido; una sesión de una hora.
- La portada (`pic0`) dura menos que una captura: sin ver.
- Sin explicar: en la consola, el cuadro 2400 sale con la animación desfasada entre versiones; no es el ritmo del sonido.

## Siguiente paso
Pendiente de respuesta del usuario: subir los relojes de la 79 a 500/222 y medir las dos versiones así.

## Trampas
- La consola solo enseña imágenes en memoria seguida (PHYCONT o de vídeo). Con memoria normal la pantalla queda negra y Vita3K no lo delata.
- vitaGL enseña su logo desde un hilo propio unos segundos después de encenderse: por eso `primera_vez.cpp` vigila y repone la imagen.
- Muchas capturas seguidas durante el arranque lo alargan (9,6 s en vez de 7): no medir a la vez.
- Turnos de consola (desde el 27-12-2026): además del permiso del usuario y de la reserva local, tomar turno en `../VitaTurnos` (`turnos.sh estado|tomar|soltar`). Sin acceso a él no se usa ninguna consola. Ver `guias/TURNOS_DE_VITAS.md` de VitaComun4Claude.
- Los archivos de prueba (`botones.txt`, `opciones.txt`...) solo funcionan con el VPK de pruebas.
- Vita3K tarda más la primera vez que abre un programa recién compilado: dar 15 s o más.
- `texturas.bin` hecho en la Vita y en el PC no son el mismo archivo (otra compresión), pero las 865 imágenes son idénticas.
