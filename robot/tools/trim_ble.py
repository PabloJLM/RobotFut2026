"""Ajuste de llantas desde la PC por Bluetooth, sin mando ni cable al robot.

La PC se conecta por BLE al robot (robot/include/ble.h), lo maneja en tramos rectos
adelante y atras, mide el giro con el yaw de la IMU y corrige el trim con el metodo
de la secante, igual que el auto ajuste del robot (robot/src/autotrim.cpp). Es una
segunda medicion independiente y deja un CSV con todas las muestras.

Necesita Python de Windows con bleak (pip install bleak). WSL no tiene Bluetooth.

Antes de correrlo
  IMU calibrada, robot en el piso con un metro libre adelante y atras.
  Si mueves el joystick del mando, el mando le gana a la PC.
  Ctrl+C detiene el robot, y si el script muere el robot para solo a los 300 ms.

Uso
  python trim_ble.py                 ajusta y aplica
  python trim_ble.py --solo-medir    mide con el trim actual sin cambiarlo
  python trim_ble.py --auto-robot    corre el auto ajuste del robot y luego lo verifica
  python trim_ble.py --ver           solo muestra la telemetria
  python trim_ble.py --cero          pone los trims en cero
"""
import argparse
import asyncio
import csv
import sys
import time

from bleak import BleakClient, BleakScanner

UUID_RX = '6E400002-B5A3-F393-E0A9-E50E24DCCA9E'
UUID_TX = '6E400003-B5A3-F393-E0A9-E50E24DCCA9E'
IMU_CALIBRADA = 0x01
TRIM_MAX = 40
TRIM_MANUAL, TRIM_AUTO = 1, 2
AUTO_TXT = {0: 'libre', 1: 'adelante', 2: 'atras', 3: 'LISTO', 4: 'sin converger', 5: 'sin IMU'}


class Robot:
    def __init__(self, cli, nivel):
        self.cli = cli
        self.nivel = nivel
        self.muestras = []   # (t_pc, yaw, gz, flags, trim_adel, trim_atras, auto_est, auto_iter, mv_l, mv_r)
        self.ultima = None
        self.joy = (0, 0)
        self.modo = TRIM_MANUAL
        self.activo = True   # manda J, en False el robot deja de obedecer a la PC

    def rx(self, _car, data):
        c = data.decode('ascii', 'replace').strip().split(',')
        if c[0] == 'T' and len(c) == 11:
            m = (time.monotonic(), int(c[2]) / 100, int(c[3]) / 10, int(c[4]),
                 int(c[5]), int(c[6]), int(c[7]), int(c[8]), int(c[9]), int(c[10]))
            self.muestras.append(m)
            self.ultima = m

    async def enviar(self, txt):
        await self.cli.write_gatt_char(UUID_RX, txt.encode('ascii'), response=False)

    async def latido(self):
        while True:
            if self.activo:
                x, y = self.joy
                await self.enviar('J,%d,%d,%d,%d' % (x, y, self.nivel, self.modo))
            await asyncio.sleep(0.05)

    async def poner_trim(self, adel, atras):
        await self.enviar('P,%d,%d' % (adel, atras))
        await asyncio.sleep(0.3)


def envolver(a):
    return (a + 180.0) % 360.0 - 180.0


def pendiente(muestras):
    """Giro en grados/s por minimos cuadrados del yaw desenvuelto contra el tiempo."""
    if len(muestras) < 4:
        return None
    ts, ys, acc, ant = [], [], 0.0, muestras[0][1]
    t0 = muestras[0][0]
    for m in muestras:
        acc += envolver(m[1] - ant)
        ant = m[1]
        ts.append(m[0] - t0)
        ys.append(acc)
    n = len(ts)
    mt, my = sum(ts) / n, sum(ys) / n
    sxx = sum((t - mt) ** 2 for t in ts)
    if sxx <= 0:
        return None
    return sum((t - mt) * (y - my) for t, y in zip(ts, ys)) / sxx


async def tramo(rb, y, a):
    """Maneja recto a.t s y devuelve (giro en grados/s positivo antihorario, muestras)."""
    rb.joy = (0, y)
    t_ini = time.monotonic()
    await asyncio.sleep(a.t)
    rb.joy = (0, 0)
    ventana = [m for m in rb.muestras if t_ini + a.arranque <= m[0] <= t_ini + a.t]
    await asyncio.sleep(a.pausa)
    return pendiente(ventana), len(ventana)


class Secante:
    """Busca r = 0, con r el giro de la trayectoria hacia la izquierda, que crece con el trim."""

    def __init__(self, pend_ini):
        self.ant = None
        self.pend = pend_ini
        self.mejor = None

    def paso(self, c, r, paso_max):
        if self.mejor is None or abs(r) < abs(self.mejor[1]):
            self.mejor = (c, r)
        if self.ant and abs(c - self.ant[0]) >= 1:
            p = (r - self.ant[1]) / (c - self.ant[0])
            if 0.3 < p < 6.0:
                self.pend = p
        self.ant = (c, r)
        d = max(-paso_max, min(paso_max, round(-r / self.pend)))
        if d == 0:
            d = -1 if r > 0 else 1
        return max(-TRIM_MAX, min(TRIM_MAX, c + d))


async def medir_y_ajustar(rb, a, ajustar):
    adel, atras = rb.ultima[4], rb.ultima[5]
    print('Trim inicial adel %+d atras %+d, joystick %d, nivel %d, tramos de %.1f s' % (
        adel, atras, a.y, a.nivel, a.t))
    s_adel, s_atras = Secante(a.pend), Secante(a.pend)
    ok_adel = ok_atras = False
    for v in range(a.vueltas):
        g1, n1 = await tramo(rb, a.y, a)
        g2, n2 = await tramo(rb, -a.y, a)
        if g1 is None or g2 is None:
            print('vuelta %d sin muestras suficientes (%d, %d)' % (v + 1, n1, n2))
            continue
        # Adelante la trayectoria a la izquierda es antihorario, atras es horario
        r_adel, r_atras = g1, -g2
        ok_adel, ok_atras = abs(r_adel) < a.ok, abs(r_atras) < a.ok
        print('vuelta %d  adel trim %+3d giro %+6.2f dps %s   atras trim %+3d giro %+6.2f dps %s   muestras %d %d' % (
            v + 1, adel, r_adel, 'ok' if ok_adel else '  ', atras, r_atras, 'ok' if ok_atras else '  ', n1, n2))
        if not ajustar:
            continue
        if ok_adel and ok_atras:
            break
        if not ok_adel:
            adel = s_adel.paso(adel, r_adel, a.paso_max)
        if not ok_atras:
            atras = s_atras.paso(atras, r_atras, a.paso_max)
        await rb.poner_trim(adel, atras)
    if ajustar:
        if not ok_adel and s_adel.mejor:
            adel = s_adel.mejor[0]
        if not ok_atras and s_atras.mejor:
            atras = s_atras.mejor[0]
        await rb.poner_trim(adel, atras)
        print('Resultado adel %+d atras %+d, %s. Ya quedo guardado en el robot.' % (
            adel, atras, 'va recto' if ok_adel and ok_atras else 'sin converger, deja el mejor medido'))


async def auto_robot(rb):
    print('Auto ajuste del robot')
    rb.modo = TRIM_AUTO
    ant = None
    while True:
        await asyncio.sleep(0.2)
        m = rb.ultima
        est = (m[6], m[7], m[4], m[5])
        if est != ant:
            print('  %s vuelta %d  trim adel %+d atras %+d' % (AUTO_TXT.get(m[6], m[6]), m[7] + 1, m[4], m[5]))
            ant = est
        if m[6] >= 3:
            break
    rb.modo = TRIM_MANUAL
    await asyncio.sleep(1.0)
    return m[6] == 3


async def ver(rb):
    while True:
        m = rb.ultima
        if m:
            print('yaw %+7.2f  gz %+6.1f  imu %s  trim adel %+d atras %+d  mv %d %d' % (
                m[1], m[2], 'ok' if m[3] & IMU_CALIBRADA else '--', m[4], m[5], m[8], m[9]))
        await asyncio.sleep(0.25)


async def principal(a):
    print('Buscando robot por BLE...')
    dev = await BleakScanner.find_device_by_filter(
        lambda d, ad: (d.name or '').startswith(a.nombre), timeout=10.0)
    if not dev:
        print('No encontre ningun %s. Revisa que el robot este encendido.' % a.nombre)
        return 1
    print('Conectando a %s %s' % (dev.name, dev.address))
    async with BleakClient(dev) as cli:
        rb = Robot(cli, a.nivel)
        rb.activo = not a.ver
        await cli.start_notify(UUID_TX, rb.rx)
        tarea = asyncio.create_task(rb.latido())
        try:
            for _ in range(30):
                if rb.ultima:
                    break
                await asyncio.sleep(0.1)
            if not rb.ultima:
                print('No llega telemetria del robot.')
                return 1
            if a.ver:
                await ver(rb)
            if a.cero:
                await rb.poner_trim(0, 0)
                print('Trims en cero')
                return 0
            if not rb.ultima[3] & IMU_CALIBRADA:
                print('La IMU no esta calibrada. Calibrala desde el mando o reinicia la NUCLEO.')
                return 1
            if a.auto_robot:
                await auto_robot(rb)
                print('Verificacion con el trim que encontro el robot')
                await medir_y_ajustar(rb, a, False)
            else:
                await medir_y_ajustar(rb, a, not a.solo_medir)
        finally:
            rb.joy = (0, 0)
            await asyncio.sleep(0.2)
            tarea.cancel()
            with open(a.csv, 'w', newline='') as f:
                w = csv.writer(f)
                w.writerow(['t_s', 'yaw', 'gz_dps', 'flags', 'trim_adel', 'trim_atras',
                            'auto_est', 'auto_iter', 'mv_l', 'mv_r'])
                t0 = rb.muestras[0][0] if rb.muestras else 0
                for m in rb.muestras:
                    w.writerow(['%.3f' % (m[0] - t0)] + list(m[1:]))
            print('Muestras en %s' % a.csv)
    return 0


def main():
    ap = argparse.ArgumentParser(description='Ajuste de llantas por BLE')
    ap.add_argument('--nombre', default='robofut-', help='prefijo o nombre BLE del robot')
    ap.add_argument('--y', type=int, default=90, help='joystick de prueba, 1 a 127')
    ap.add_argument('--nivel', type=int, default=2, help='nivel de velocidad, 0 a 2')
    ap.add_argument('--t', type=float, default=1.3, help='s por tramo')
    ap.add_argument('--arranque', type=float, default=0.4, help='s que no se miden al acelerar')
    ap.add_argument('--pausa', type=float, default=0.8, help='s detenido entre tramos')
    ap.add_argument('--vueltas', type=int, default=6)
    ap.add_argument('--ok', type=float, default=1.0, help='grados/s para dar por recto')
    ap.add_argument('--pend', type=float, default=1.5, help='grados/s por por ciento, primera estimacion')
    ap.add_argument('--paso-max', type=int, default=10)
    ap.add_argument('--solo-medir', action='store_true')
    ap.add_argument('--auto-robot', action='store_true')
    ap.add_argument('--ver', action='store_true')
    ap.add_argument('--cero', action='store_true')
    ap.add_argument('--csv', default=time.strftime('trim_%Y%m%d_%H%M%S.csv'))
    try:
        sys.exit(asyncio.run(principal(ap.parse_args())))
    except KeyboardInterrupt:
        print('cancelado, el robot se detiene solo')


if __name__ == '__main__':
    main()
