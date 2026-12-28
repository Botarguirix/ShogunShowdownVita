# Checkpoint

**28-12-2026, madrugada.** Se reescribe entero cada vez; lo terminado va a [ROADMAP](ROADMAP.md).

## Versión buena
- **1.0.2 (`01.02`)**, publicada: `build/vita_vm/shogun.vpk` (de jugar, `SHGN00001`), SHA-256 `B49422B42522C7D730BD2B1352702A8C9A588CD11724F84A05A108C764D32DC8`. La consola lee la lógica; el VPK no lleva código del juego.
- En la Vita 74 (la misma que la 67) sigue la 1.0.1 (la 1.0.2 no se ha instalado). «Shogun PRUEBAS» se borró a petición del usuario (el PC lo sigue compilando para Vita3K; no se publica).
- La partida del usuario está repuesta. Ninguna reserva tomada.
- En GitHub: código y release `v1.0.2` (VPK de jugar y convertidor).

## A medias
- La versión traducida (`compila.sh vita`) compila con los cambios de la 00.15, sin probar.

## Siguientes pasos
1. La portada (`pic0`) dura menos que una captura: sin ver. Icono y LiveArea, vistos bien.
2. Velocidad: medir a 500/222 (los sube el usuario); quitar los tirones de la primera vez preparando funciones durante la carga.
3. Repasar menús, héroes y jefes con la máquina.
4. Sin explicar: en la consola, el cuadro 2400 sale con la animación desfasada entre versiones; no es el ritmo del sonido.

## Trampas
- La consola solo enseña imágenes en memoria seguida (PHYCONT o de vídeo). Con memoria normal la pantalla queda negra y Vita3K no lo delata.
- vitaGL enseña su logo desde un hilo propio unos segundos después de encenderse: por eso `primera_vez.cpp` vigila y repone la imagen.
- Muchas capturas seguidas durante el arranque lo alargan (9,6 s en vez de 7): no medir a la vez.
- Turnos de consola (desde el 27-12-2026): además del permiso del usuario y de la reserva local, tomar turno en `../VitaTurnos` (`turnos.sh estado|tomar|soltar`). Sin acceso a él no se usa ninguna consola. Ver `guias/TURNOS_DE_VITAS.md` de VitaComun4Claude.
- Los archivos de prueba (`botones.txt`, `opciones.txt`...) solo funcionan con el VPK de pruebas.
- Vita3K tarda más la primera vez que abre un programa recién compilado: dar 15 s o más.
- `texturas.bin` hecho en la Vita y en el PC no son el mismo archivo (otra compresión), pero las 865 imágenes son idénticas.
