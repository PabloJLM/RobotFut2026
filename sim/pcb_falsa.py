"""PCB falsa para probar el simulador sin hardware.

Abre un servidor TCP, el simulador se conecta con --puerto socket://localhost:7777.
Manda líneas S a 50 Hz siguiendo una rutina de prueba, eventos K y C y algunos logs #.
Lee las líneas I y aplica la misma mezcla, rampa y asistencia de rumbo que el robot,
así sirve también para probar la asistencia en lazo cerrado con la IMU simulada.

Uso
  py pcb_falsa.py                 rutina de prueba en bucle
  py pcb_falsa.py --sin-asist     igual, sin asistencia de rumbo
"""
import argparse
import socket
import threading
import time

# Rutina, cada paso es (duración s, y, x, golpe ms, comentario). y y x de -1 a 1, x positiva gira a la derecha.
RUTINA = [
    (3.0, 0.0, 0.0, 0, 'espera calibracion'),
    (2.0, 0.6, 0.0, 0, 'adelante con asistencia'),
    (1.0, 0.0, 0.5, 0, 'giro a la derecha'),
    (2.0, 0.6, 0.0, 0, 'adelante'),
    (0.5, 0.0, 0.0, 300, 'golpe 300 ms'),
    (1.5, -0.5, 0.0, 0, 'reversa'),
    (1.5, 0.0, -0.8, 0, 'giro a la izquierda'),
    (0.5, 0.0, 0.0, 1500, 'golpe largo'),
    (1.0, 0.0, 0.0, 0, 'failsafe simulado'),
    (0.5, 0.0, 0.0, -1, 'pide calibrar IMU'),
]

kp = 15.0    # mv por grado
kd = 1.5     # mv por grado/s
rampa = 3000.0  # mv por segundo
nivel = 800
zona_x = 0.05


class EstadoImu:
    def __init__(self):
        self.flags = 0
        self.gz = 0.0    # grados/s
        self.yaw = 0.0   # grados
        self.n = 0


def leer_imu(con, imu):
    buf = b''
    while True:
        try:
            d = con.recv(1024)
        except OSError:
            return
        if not d:
            return
        buf += d
        while b'\n' in buf:
            linea, buf = buf.split(b'\n', 1)
            c = linea.decode('ascii', 'replace').strip().split(',')
            if c[0] == 'I' and len(c) == 6:
                imu.flags = int(c[1])
                imu.gz = int(c[2]) / 10
                imu.yaw = int(c[3]) / 100
                imu.n += 1


def envolver(a):
    return (a + 180) % 360 - 180


def correr(con, asist):
    imu = EstadoImu()
    threading.Thread(target=leer_imu, args=(con, imu), daemon=True).start()
    enviar = lambda txt: con.sendall(txt.encode('ascii'))  # noqa: E731
    enviar('# pcb falsa lista\n')
    seq = 0
    mv = [0.0, 0.0]
    sp_yaw = None
    t0 = time.monotonic()
    t_sig = t0
    i_paso, t_paso = 0, t0
    hecho = False
    t_log = t0
    while True:
        t = time.monotonic()
        dur, y, x, golpe, nombre = RUTINA[i_paso]
        if t - t_paso >= dur:
            i_paso = (i_paso + 1) % len(RUTINA)
            t_paso, hecho = t, False
            dur, y, x, golpe, nombre = RUTINA[i_paso]
            enviar('# paso %s\n' % nombre)
            print('paso', nombre)
        if not hecho:
            hecho = True
            if golpe > 0:
                enviar('K,%d\n' % golpe)
            elif golpe < 0:
                enviar('C\n')
        failsafe = nombre.startswith('failsafe')

        # Mezcla como en el robot
        calibrada = imu.flags & 1
        activa = asist and calibrada and y != 0 and abs(x) < zona_x
        mv_turn = 0.0
        if activa:
            if sp_yaw is None:
                sp_yaw = imu.yaw
            e = envolver(sp_yaw - imu.yaw)
            mv_turn = kp * e - kd * imu.gz
        else:
            sp_yaw = None
        izq, der = y + x, y - x
        k = max(1.0, abs(izq), abs(der))
        sp = [izq / k * nivel - mv_turn, der / k * nivel + mv_turn]
        if failsafe:
            sp = [0.0, 0.0]
        dt = 0.02
        for j in range(2):
            mv[j] += max(-rampa * dt, min(rampa * dt, sp[j] - mv[j]))
            mv[j] = max(-1000.0, min(1000.0, mv[j]))
        flags = (1 if activa else 0) | (0 if failsafe else 2) | (4 if failsafe else 0)
        enviar('S,%d,%d,%d,%d,%d\n' % (seq, round(mv[0]), round(mv[1]), flags, nivel))
        seq = (seq + 1) % 256

        if t - t_log >= 1.0:
            print('yaw %+7.2f  gz %+6.1f  flags %d  lineas I %d' % (imu.yaw, imu.gz, imu.flags, imu.n))
            imu.n = 0
            t_log = t
        t_sig += 0.02
        espera = t_sig - time.monotonic()
        if espera > 0:
            time.sleep(espera)


def main():
    ap = argparse.ArgumentParser(description='PCB falsa para el simulador')
    ap.add_argument('--puerto', type=int, default=7777)
    ap.add_argument('--sin-asist', action='store_true')
    args = ap.parse_args()
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(('127.0.0.1', args.puerto))
    srv.listen(1)
    print('esperando al simulador en socket://localhost:%d' % args.puerto)
    while True:
        con, _ = srv.accept()
        con.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        print('simulador conectado')
        try:
            correr(con, not args.sin_asist)
        except OSError:
            print('simulador desconectado')
        con.close()


if __name__ == '__main__':
    main()
