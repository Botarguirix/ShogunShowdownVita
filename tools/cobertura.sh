#!/bin/bash
# Traduce el juego entero (sin ejecutarlo) para saber cuanto cubre el traductor y que falta en el motor.
cd "$(dirname "$0")/.."
JUEGO="${SHOGUN_DATOS:-C:/Program Files (x86)/Steam/steamapps/common/Shogun Showdown/ShogunShowdown_Data}"
PY="${PYTHON:-$(command -v py >/dev/null && py -3 -c "import sys;print(sys.executable)" | tr -d "\r" || command -v python)}"
. tools/traduccion.sh
"$PY" tools/traductor/traduce.py "$JUEGO/Managed" build/gen_todo "${TRADUCE[@]}" --todo --partes 48
