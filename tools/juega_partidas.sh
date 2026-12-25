#!/bin/bash
# Juega solo 4 partidas repetibles a la vez en PC y guarda fotos, sonido y registro en work/partidas/<nombre>.
# Uso: tools/juega_partidas.sh <exe> <nombre>   (BASE= partida con el tutorial hecho, N= cuadros, FOTOS=100,200, BOTS="100001 400004")
cd "$(dirname "$0")/.."; PY="${PYTHON:-$(py -3 -c "import sys;print(sys.executable)" | tr -d "\r")}"
D="${SHOGUN_DATOS:-C:/Program Files (x86)/Steam/steamapps/common/Shogun Showdown/ShogunShowdown_Data}"; B="${BASE:-work/base}"; r=work/partidas/$2
[ -n "$2" ] && [ -f "$1" ] || { sed -n 3p "$0"; exit 2; }
[ -f "$B/SaveData.dat" ] || { echo "falta una partida con el tutorial hecho en $B (ver docs/HERRAMIENTAS.md)"; exit 1; }
mkdir -p "$r"
for b in ${BOTS:-100001 100013 400004 211001}; do
  ( rm -rf "$r/p$b"; cp -r "$B" "$r/p$b"; "$PY" tools/pulsa.py "$r/$b.txt" 150 50 x x x x nada*6 bot$b > /dev/null
    PARTIDA=$r/p$b BOTONES=$r/$b.txt AZAR=1798200000 IDIOMA=es SONIDO=$r/$b.wav FOTOS=${FOTOS:-$(seq -s, 300 150 4500)} timeout 110 "$1" "$D" level0 "$r/$b.bmp" ${N:-4500} > "$r/$b.log" 2>&1
    echo "$b: codigo $?, $(grep -c '^EXCEP\|EXCEPCION' "$r/$b.log") excepciones, $(ls "$r/${b}"_*.bmp 2>/dev/null | wc -l) fotos" ) &
done; wait
