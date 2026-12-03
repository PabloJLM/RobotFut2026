"""Enlace BLE con el mando real, directo a la PC.

El mando hace de periférico con el servicio UART de Nordic (NUS) y manda por notificación
líneas de texto M,seq,x,y,botones, ver docs/sim_protocol.md. El simulador corre la lógica
del robot con esas entradas, igual que en modo teclado.
Se conecta a un dispositivo por nombre o por dirección y si se cae reintenta cada segundo.
"""
import asyncio
import queue
import threading
import time

from bleak import BleakClient, BleakScanner

NUS_SERVICIO = '6e400001-b5a3-f393-e0a9-e50e24dcca9e'
NUS_TX = '6e400003-b5a3-f393-e0a9-e50e24dcca9e'   # mando a PC, notificación


def escanear(segundos=4.0):
    """Lista de (nombre, dirección) de los dispositivos BLE cercanos. Los NUS van primero."""
    async def _buscar():
        res = await BleakScanner.discover(timeout=segundos, return_adv=True)
        out = []
        for dev, adv in res.values():
            nus = NUS_SERVICIO in [u.lower() for u in (adv.service_uuids or [])]
            nombre = dev.name or adv.local_name or ''
            if nombre or nus:
                out.append((not nus, nombre, dev.address))
        out.sort()
        return [(n, a) for _, n, a in out]
    return asyncio.run(_buscar())


class EnlaceBle:
    def __init__(self, destino, ver_logs=False):
        self.destino = destino            # nombre o dirección
        self.ver_logs = ver_logs
        self.abierto = False
        self.estado = 'buscando'
        self.error = ''
        self.lock = threading.Lock()
        self.m = None                     # última línea M válida como dict
        self.t_m = 0.0
        self.eventos = queue.Queue()
        self.n_m = 0
        self.n_malas = 0
        self.n_perdidas = 0
        self.hz_m = 0.0
        self._seq_prev = None
        self._buf = b''
        self._vivo = True
        self._hilo = threading.Thread(target=self._correr, daemon=True)
        self._hilo.start()

    def cerrar(self):
        self._vivo = False

    def ultimo_m(self):
        """Devuelve (dict o None, edad en s)."""
        with self.lock:
            if self.m is None:
                return None, float('inf')
            return dict(self.m), time.monotonic() - self.t_m

    def _correr(self):
        asyncio.run(self._bucle())

    async def _bucle(self):
        n_ant, t_ant = 0, time.monotonic()
        while self._vivo:
            try:
                self.estado = 'buscando'
                dev = await BleakScanner.find_device_by_filter(self._coincide, timeout=5.0)
                if dev is None:
                    self.error = 'no se encuentra %s' % self.destino
                    continue
                self.estado = 'conectando'
                caido = asyncio.Event()
                async with BleakClient(dev, disconnected_callback=lambda c: caido.set()) as cli:
                    self._buf = b''
                    self._seq_prev = None
                    await cli.start_notify(NUS_TX, self._notif)
                    self.abierto, self.error, self.estado = True, '', 'conectado'
                    while self._vivo and not caido.is_set():
                        await asyncio.sleep(0.25)
                        t = time.monotonic()
                        if t - t_ant >= 1.0:
                            self.hz_m = (self.n_m - n_ant) / (t - t_ant)
                            n_ant, t_ant = self.n_m, t
            except Exception as e:
                self.error = str(e)[:60]
            self.abierto = False
            if self._vivo:
                await asyncio.sleep(1.0)

    def _coincide(self, dev, adv):
        d = self.destino.lower()
        return d == dev.address.lower() or d in (dev.name or adv.local_name or '').lower()

    def _notif(self, _car, datos):
        self._buf += bytes(datos)
        while b'\n' in self._buf:
            linea, self._buf = self._buf.split(b'\n', 1)
            self.procesar(linea.decode('ascii', 'replace').strip())
        if len(self._buf) > 512:
            self._buf = b''

    def procesar(self, linea):
        if not linea:
            return
        if linea.startswith('#'):
            if self.ver_logs:
                print(linea)
            return
        c = linea.split(',')
        try:
            if c[0] != 'M' or len(c) != 5:
                raise ValueError
            seq, x, y, btn = (int(k) for k in c[1:])
            if not (0 <= seq <= 255 and -127 <= x <= 127 and -127 <= y <= 127):
                raise ValueError
        except ValueError:
            self.n_malas += 1
            return
        if self._seq_prev is not None:
            self.n_perdidas += (seq - self._seq_prev - 1) % 256
        self._seq_prev = seq
        with self.lock:
            self.m = dict(seq=seq, x=x, y=y, up=bool(btn & 1), down=bool(btn & 2))
            self.t_m = time.monotonic()
        self.n_m += 1
