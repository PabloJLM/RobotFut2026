"""Enlace serial con la PCB según docs/sim_protocol.md.

Un hilo lee líneas S, K, C y logs. Otro manda la línea I a 100 Hz.
El puerto puede ser COMx, /dev/ttyACMx o socket://localhost:7777 para la PCB falsa.
Si el puerto se cae, reintenta abrirlo cada segundo.
"""
import collections
import queue
import threading
import time

import serial


class Enlace:
    def __init__(self, puerto, baud, cfg, fuente_imu, ver_logs=False):
        self.puerto = puerto
        self.baud = baud
        self.cfg = cfg
        self.fuente_imu = fuente_imu      # función que devuelve la línea I actual
        self.ver_logs = ver_logs
        self.ser = None
        self.abierto = False
        self.error = ''
        self.lock = threading.Lock()
        self.s = None                     # última línea S válida como dict
        self.t_s = 0.0
        self.eventos = queue.Queue()      # ('K', ms) o ('C',)
        self.logs = collections.deque(maxlen=6)
        self.n_s = 0
        self.n_malas = 0
        self.n_perdidas = 0
        self.hz_s = 0.0
        self._seq_prev = None
        self._vivo = True
        threading.Thread(target=self._rx, daemon=True).start()
        threading.Thread(target=self._tx, daemon=True).start()

    def cerrar(self):
        self._vivo = False
        if self.ser:
            try:
                self.ser.close()
            except Exception:
                pass

    def ultimo_s(self):
        """Devuelve (dict o None, edad en s)."""
        with self.lock:
            if self.s is None:
                return None, float('inf')
            return dict(self.s), time.monotonic() - self.t_s

    def _abrir(self):
        ser = serial.serial_for_url(self.puerto, do_not_open=True, baudrate=self.baud, timeout=0.05)
        ser.dtr = self.cfg['dtr']
        ser.rts = self.cfg['rts']
        ser.open()
        self.ser = ser
        self.abierto = True
        self.error = ''

    def _rx(self):
        buf = b''
        n_ant, t_ant = 0, time.monotonic()
        while self._vivo:
            if not self.abierto:
                try:
                    self._abrir()
                    buf = b''
                except Exception as e:
                    self.error = str(e)
                    time.sleep(1.0)
                    continue
            try:
                datos = self.ser.read(max(1, self.ser.in_waiting))
            except Exception as e:
                self.error = str(e)
                self.abierto = False
                try:
                    self.ser.close()
                except Exception:
                    pass
                continue
            buf += datos
            while b'\n' in buf:
                linea, buf = buf.split(b'\n', 1)
                self._procesar(linea.decode('ascii', 'replace').strip())
            if len(buf) > 4096:
                buf = b''
            t = time.monotonic()
            if t - t_ant >= 1.0:
                self.hz_s = (self.n_s - n_ant) / (t - t_ant)
                n_ant, t_ant = self.n_s, t

    def _procesar(self, linea):
        if not linea:
            return
        if linea.startswith('#'):
            self.logs.append(linea)
            if self.ver_logs:
                print(linea)
            return
        campos = linea.split(',')
        try:
            if campos[0] == 'S' and len(campos) == 6:
                seq, mv_l, mv_r, flags, level = (int(c) for c in campos[1:])
                if not (0 <= seq <= 255 and -1000 <= mv_l <= 1000 and -1000 <= mv_r <= 1000):
                    raise ValueError
                if self._seq_prev is not None:
                    self.n_perdidas += (seq - self._seq_prev - 1) % 256
                self._seq_prev = seq
                with self.lock:
                    self.s = dict(seq=seq, mv_l=mv_l, mv_r=mv_r, flags=flags, level=level)
                    self.t_s = time.monotonic()
                self.n_s += 1
            elif campos[0] == 'K' and len(campos) == 2:
                self.eventos.put(('K', int(campos[1])))
            elif campos[0] == 'C' and len(campos) == 1:
                self.eventos.put(('C',))
            else:
                raise ValueError
        except ValueError:
            self.n_malas += 1
            if self.ver_logs:
                print('linea no valida', repr(linea))

    def _tx(self):
        periodo = 1.0 / self.cfg['hz_imu']
        t_sig = time.monotonic()
        while self._vivo:
            t_sig += periodo
            espera = t_sig - time.monotonic()
            if espera > 0:
                time.sleep(espera)
            elif espera < -0.1:
                t_sig = time.monotonic()  # nos atrasamos mucho, se reinicia la cuenta
            if self.abierto:
                try:
                    self.ser.write(self.fuente_imu().encode('ascii'))
                except Exception as e:
                    self.error = str(e)
