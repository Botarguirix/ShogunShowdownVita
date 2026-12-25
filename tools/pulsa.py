"""Escribe un archivo de pulsaciones de prueba. Uso: pulsa.py salida.txt inicio paso x o abajo arriba izq der inicio= ... (nombre*n repite)"""
import sys
N = {'x': 'buttonSouth', 'o': 'buttonEast', 'c': 'buttonWest', 't': 'buttonNorth', 'arriba': 'dpad/up', 'abajo': 'dpad/down', 'izq': 'dpad/left', 'der': 'dpad/right', 'l': 'leftShoulder', 'r': 'rightShoulder', 'l2': 'leftTrigger', 'r2': 'rightTrigger', 'start': 'start', 'select': 'select', 'nada': None,
     'vl': 'vitaL', 'vr': 'vitaR', 'ti': 'toqueIzq', 'td': 'toqueDer', 'parriba': 'leftStick/up', 'pabajo': 'leftStick/down'}
t, p = int(sys.argv[2]), int(sys.argv[3])
with open(sys.argv[1], 'w', newline='\n') as f:
    for a in sys.argv[4:]:
        if a.startswith('bot'):   # bot1, bot2...: jugador automatico desde aqui
            f.write('%d BOT %s\n' % (t, a[3:])); continue
        n, _, k = a.partition('*')
        for _ in range(int(k or 1)):
            if N[n]:
                f.write('%d %s 6\n' % (t, N[n]))
            t += p
print(t)
