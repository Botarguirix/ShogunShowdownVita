#!/bin/bash
# Traduce la logica y compila. Uso: tools/compila.sh pc|vita|todo|prueba
#   vmpc|vmvita: sin traducir nada; el programa lee la logica de las librerias del juego (src/vm)
set -e
GEN=build/gen OBJ=build/pc/obj EXE=build/pc/shogun_pc.exe
[ "$1" = prueba ] && GEN=build/gen_prueba OBJ=build/pc/obj_prueba EXE=build/pc/prueba.exe
cd "$(dirname "$0")/.."
export VITASDK="${VITASDK:-C:/vitasdk}"; export PATH="/c/msys64/ucrt64/bin:$(cygpath -u "$VITASDK")/bin:$PATH"
JUEGO="${SHOGUN_DATOS:-C:/Program Files (x86)/Steam/steamapps/common/Shogun Showdown/ShogunShowdown_Data}"
PY="${PYTHON:-$(command -v py >/dev/null && py -3 -c "import sys;print(sys.executable)" | tr -d "\r" || command -v python)}"
. tools/traduccion.sh
[ -f build/cs/VitaPuente.dll ] && [ -z "$(find src/cs tools/compila_cs.ps1 -newer build/cs/VitaPuente.dll)" ] || pwsh -NoProfile -File tools/compila_cs.ps1 "$JUEGO/Managed"
if [[ $1 == vm* ]]; then
  mkdir -p build/vm; "$PY" tools/genera_nativas.py build/vm/nativas.nuevo; cmp -s build/vm/nativas.nuevo build/vm/nativas.cpp || cp build/vm/nativas.nuevo build/vm/nativas.cpp
  if [ "$1" = vmvita ]; then cmake -S . -B build/vita_vm -G Ninja -DMAQUINA=ON -DARTE="${SHOGUN_ARTE:-}" >/dev/null; cmake --build build/vita_vm; exit; fi
  OBJ=build/pc/obj_vm EXE=build/pc/shogun_vm.exe; mkdir -p $OBJ
  F="-std=c++17 -O2 -DMAQUINA ${EXTRA:-} -Isrc/vm -Isrc -fwrapv -fno-strict-aliasing -ffp-contract=off -Wall -Wextra -Wno-invalid-offsetof"
  for f in src/unity/*.cpp src/rt/*.cpp src/audio/*.cpp src/dibujo/*.cpp src/mods/*.cpp src/prepara/*.cpp src/pc/*.cpp src/vm/*.cpp build/vm/nativas.cpp; do
    [ $f = src/vm/prueba_vm.cpp ] && continue; o=$OBJ/$(basename "$f" .cpp).o
    if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ -n "$(find src -name '*.h' -newer "$o")" ]; then echo "g++ $F -c '$f' -o '$o'"; fi
  done | xargs -d '\n' -P 12 -I{} bash -c '{}'
  g++ $OBJ/*.o -static -o $EXE -lvorbis -logg -lz
  g++ $F src/vm/prueba_vm.cpp $(ls $OBJ/*.o | grep -vE "/(main_pc|prueba).o") -static -o build/pc/prueba_vm.exe -lvorbis -logg -lz; echo "PC (maquina) listo"; exit
fi
"$PY" tools/traductor/traduce.py "$JUEGO/Managed" $GEN "${TRADUCE[@]}" --partes 24 $([ "$1" = prueba ] && echo --pruebas || true)
if [ "$1" != vita ]; then
  mkdir -p $OBJ
  F="-std=c++17 -O2 -Isrc -I$GEN -fwrapv -fno-strict-aliasing -ffp-contract=off $([ "$1" = prueba ] && echo -DPRUEBA || true)"
  for f in src/unity/*.cpp src/rt/*.cpp src/audio/*.cpp src/dibujo/*.cpp src/mods/*.cpp src/prepara/*.cpp src/pc/*.cpp $GEN/*.cpp; do
    o=$OBJ/$(basename "$f" .cpp).o; W="-Wall -Wextra -Wno-invalid-offsetof"; [[ $f == build/* ]] && W="-w -O1"
    if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ $GEN/tipos.h -nt "$o" ] || [ -n "$(find src -name '*.h' -newer "$o")" ]; then echo "g++ $F $W -c '$f' -o '$o'"; fi
  done | xargs -d '\n' -P 12 -I{} bash -c '{}'
  for o in $OBJ/codigo_*.o; do [ -f $GEN/$(basename $o .o).cpp ] || rm -f "$o"; done
  g++ $OBJ/*.o -static -o $EXE -lvorbis -logg -lz
  echo "PC listo"
fi
if [ "$1" != pc ] && [ "$1" != prueba ]; then cmake -S . -B build/vita -G Ninja -DARTE="${SHOGUN_ARTE:-}" >/dev/null && cmake --build build/vita; fi
