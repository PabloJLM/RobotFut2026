"""IMU simulada. Imita a la NUCLEO con MPU6050 y arma la línea I de docs/sim_protocol.md.

Integra el yaw con el giroscopio medido, igual que la IMU real, así el sesgo y el ruido
producen deriva. La calibración promedia gz por t_calib y ese promedio se resta después.
"""
import math
import random

G = 9.80665


def envolver_deg(a):
    return (a + 180.0) % 360.0 - 180.0


def i16(v):
    return int(max(-32768, min(32767, round(v))))


class ImuSim:
    def __init__(self, cfg):
        self.t_calib = cfg['t_calib']
        self.sesgo = cfg['sesgo_gz_dps']
        self.ruido_gz = cfg['ruido_gz_dps']
        self.ruido_acc = cfg['ruido_acc_mg']
        self.fc = cfg['filtro_acc_hz']
        self.est = 0.0          # sesgo estimado en la calibración
        self.yaw = 0.0          # grados
        self.gz = 0.0           # grados por segundo, ya sin el sesgo estimado
        self.ax = self.ay = 0.0  # mg filtrados
        self.calibrado = False
        self.t_cal = 0.0
        self.suma = 0.0
        self.n = 0
        if cfg['calibrar_al_inicio']:
            self.calibrar()
        else:
            self.calibrado = True
        self.linea = self._linea()

    @property
    def calibrando(self):
        return self.t_cal > 0

    @property
    def flags(self):
        return (1 if self.calibrado else 0) | (2 if self.calibrando else 0)

    def calibrar(self):
        """Evento C. Yaw a cero, calibrando por t_calib y luego calibrada."""
        self.yaw = 0.0
        self.t_cal = self.t_calib
        self.calibrado = False
        self.suma = 0.0
        self.n = 0

    def paso(self, dt, wz, ax_w, ay_w, psi):
        """wz en rad/s, aceleración del mundo en m/s2, psi rumbo real en rad."""
        gz_med = math.degrees(wz) + self.sesgo
        if self.ruido_gz:
            gz_med += random.gauss(0, self.ruido_gz)
        if self.calibrando:
            self.suma += gz_med
            self.n += 1
            self.t_cal -= dt
            self.yaw = 0.0
            if self.t_cal <= 0:
                self.t_cal = 0.0
                self.est = self.suma / max(1, self.n)
                self.calibrado = True
                self.yaw = 0.0
            self.gz = gz_med - self.est
        else:
            self.gz = gz_med - self.est
            self.yaw = envolver_deg(self.yaw + self.gz * dt)

        # Acelerómetro en el marco del robot, con pasa bajas de primer orden
        c, s = math.cos(psi), math.sin(psi)
        ax = (ax_w * c + ay_w * s) / G * 1000
        ay = (-ax_w * s + ay_w * c) / G * 1000
        if self.ruido_acc:
            ax += random.gauss(0, self.ruido_acc)
            ay += random.gauss(0, self.ruido_acc)
        k = 1 - math.exp(-2 * math.pi * self.fc * dt)
        self.ax += (ax - self.ax) * k
        self.ay += (ay - self.ay) * k
        self.linea = self._linea()

    def _linea(self):
        yaw = int(round(self.yaw * 100))
        yaw = max(-18000, min(18000, yaw))
        return 'I,%d,%d,%d,%d,%d\n' % (self.flags, i16(self.gz * 10), yaw, i16(self.ax), i16(self.ay))
