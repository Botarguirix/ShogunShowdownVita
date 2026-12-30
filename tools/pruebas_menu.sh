#!/bin/bash
# Recorre el menu en PC con pulsaciones, todo a la vez. Deja imagenes en work/capturas y registros en work/pr.  Con EXE=build/pc/shogun_vm.exe usa la version maquina y apunta sus funciones en work/pr/<nombre>.fun.
cd "$(dirname "$0")/.."; PY="${PYTHON:-$(py -3 -c "import sys;print(sys.executable)" | tr -d "\r")}"
D="${SHOGUN_DATOS:-C:/Program Files (x86)/Steam/steamapps/common/Shogun Showdown/ShogunShowdown_Data}"; mkdir -p work/capturas work/pr
prueba() { # nombre idioma fotos cuadros pulsaciones...
  n=$1; i=$2; fo=$3; c=$4; shift 4
  [ "$n" = "${n#=}" ] && rm -rf work/pr/$n; n=${n#=}; mkdir -p work/pr/$n   # con "=" delante se conserva la partida anterior
  $PY tools/pulsa.py work/pr/$n.txt 150 30 "$@" >/dev/null
  PILA=1 PARTIDA=work/pr/$n BOTONES=work/pr/$n.txt FOTOS=$fo IDIOMA=$i APRENDE=${EXE:+work/pr/$n.fun} timeout 100 "${EXE:-build/pc/shogun_pc.exe}" "$D" level0 work/capturas/$n.bmp $c 2>&1 | $PY tools/pila.py > work/pr/$n.log; $PY tools/mosaico.py $n $fo; }
( prueba son es 260,320,410,500,590,680 720 x nada abajo x abajo x nada der*3 abajo der*2 o nada o
  cp work/capturas/son.png work/capturas/son1.png; cp work/pr/son.log work/pr/son1.log; prueba =son en 140,260,320 330 x nada abajo x abajo x nada   # segunda vez: debe recordar lo guardado
  rm -rf work/pr/bor; cp -r work/pr/son work/pr/bor; prueba =bor es 470,590,650,690,780,900 910 x nada abajo x abajo*4 x nada abajo*4 x nada abajo x ) &   # borra la partida: no debe quedar ningun archivo
prueba con es 330,360,450,540,630,720 760 x nada abajo x abajo*3 x nada abajo x nada x nada l nada o &
prueba idi es 410,440,500,560,620,680,740 800 x nada abajo x abajo*5 der nada der nada der nada der nada der nada der nada izq &
prueba vid en 330,400,460,520,580,640 660 x nada abajo x abajo*2 x nada abajo x abajo x o nada abajo*2 x nada abajo &
prueba nue en 200,260,300,340,420,500 560 x nada x nada &
prueba sal en 200,230 700 x nada arriba x &
prueba tec es 590,650,715,765,800,850 860 x nada abajo x abajo*3 x nada abajo*2 x nada abajo x nada abajo x nada r o nada abajo &   # cambiar una tecla: el mando solo puede cancelar
prueba mou es 470,530,590,650,710,800 850 x nada abajo x abajo*3 x nada abajo*3 x nada abajo x nada abajo x nada*2 o &
wait
echo "archivos tras borrar: $(ls work/pr/bor | wc -l) (debe ser 0)"
for n in son1 son bor tec mou con idi vid nue sal; do echo "== $n"; grep -v "Steamworks\|No save data\|^camara\|^archivos\|sin traducir\|^escena" work/pr/$n.log | cut -c1-500 | sort | uniq -c | head -12; done
