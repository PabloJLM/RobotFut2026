"""Mando virtual del modo teclado.

Copia los botones y el menú del mando real, mando/src/main.cpp y mando/src/menu.cpp,
y la lógica del robot, robot/src/main.cpp, control.cpp y cancha.cpp.
  UP al presionar da el golpe con t_kick.
  DOWN al soltar cambia el nivel, salvo que se haya tocado UP durante la pulsación.
  UP y DOWN juntos 1 s entran o salen del menú. En el menú el robot queda quieto.
  En el menú el joystick arriba y abajo mueve el cursor y a los lados ajusta.
  UP corto pasa a la siguiente opción, DOWN corto cambia o ejecuta la opción.
"""
import math

N_NIVELES = 4
T_KICK_MIN, T_KICK_MAX, T_KICK_PASO = 50, 1500, 50
T_COMBO = 1.0       # s, UP y DOWN juntos
T_REP = 0.25        # s, repetición al mantener el joystick en el menú
JOY_UMBRAL = 64
T_CICLO = 0.02      # ciclo del robot, 50 Hz
MV_MAX = 1000
ITEMS = ('t_kick', 'nivel', 'asistencia', 'control', 'calibrar IMU')


def envolver(a):
    return (a + 180.0) % 360.0 - 180.0


def direccion(v):
    return 1 if v > JOY_UMBRAL else (-1 if v < -JOY_UMBRAL else 0)


class MandoVirtual:
    def __init__(self, cfg):
        self.cfg = cfg
        self.t_kick = cfg['t_kick_ms']
        self.nivel = cfg['nivel']
        self.asist = cfg['asist']
        self.control = cfg['control']      # 'relativo' o 'cancha'
        self.menu = False
        self.item = 0
        self.t = 0.0
        self.up_ant = self.down_ant = False
        self.combo_activo = self.combo_usado = False
        self.t_combo = 0.0
        self.down_cancelado = self.up_sucio = self.down_sucio = False
        self.nav_ant = (0, 0)
        self.t_rep = 0.0
        # Robot
        self.mv = [0.0, 0.0]
        self.acum = 0.0
        self.reversa = False
        self.sp_yaw = None
        self.asist_activa = False
        self.en_cancha = False

    # Mando
    def _combo(self, up, down):
        if up and down:
            if not self.combo_activo:
                self.combo_activo, self.t_combo = True, self.t
            if not self.combo_usado and self.t - self.t_combo >= T_COMBO:
                self.combo_usado = True
                self.menu = not self.menu
                if self.menu:
                    self.item, self.nav_ant = 0, (0, 0)
        else:
            self.combo_activo = False
            if not up and not down:
                self.combo_usado = False

    def _cortos(self, up, down):
        if up and not self.up_ant:
            self.up_sucio = down
        if down and not self.down_ant:
            self.down_sucio = up
        if up and down:
            self.up_sucio = self.down_sucio = True
        return (not up and self.up_ant and not self.up_sucio,
                not down and self.down_ant and not self.down_sucio)

    def _juego(self, up, down):
        """Devuelve t_kick si hay golpe."""
        if down and not self.down_ant:
            self.down_cancelado = up
        if up and down:
            self.down_cancelado = True
        if self.menu or self.combo_usado:
            return 0
        golpe = 0
        if up and not self.up_ant and not down:
            golpe = self.t_kick
        if not down and self.down_ant:
            if not self.down_cancelado:
                self.nivel = (self.nivel + 1) % N_NIVELES
            self.down_cancelado = False
        return golpe

    def _menu(self, x, y, up_corto, down_corto):
        """Devuelve True si se pidió calibrar la IMU."""
        dx, dy = direccion(x), direccion(y)
        flanco = (dx, dy) != self.nav_ant
        self.nav_ant = (dx, dy)
        joy = not (dx == 0 and dy == 0) and (flanco or self.t - self.t_rep >= T_REP)
        if joy:
            self.t_rep = self.t
        if up_corto:
            self.item = (self.item + 1) % len(ITEMS)
            return False
        vuelta = False
        if down_corto:
            dx, dy, flanco, vuelta = 1, 0, True, True
        elif not joy:
            return False
        if dy:
            self.item = (self.item - dy) % len(ITEMS)   # adelante sube el cursor
            return False
        it = ITEMS[self.item]
        if it == 't_kick':
            t = self.t_kick + dx * T_KICK_PASO
            if vuelta and t > T_KICK_MAX:
                t = T_KICK_MIN
            self.t_kick = max(T_KICK_MIN, min(T_KICK_MAX, t))
        elif it == 'nivel':
            n = self.nivel + dx
            if vuelta and n >= N_NIVELES:
                n = 0
            self.nivel = max(0, min(N_NIVELES - 1, n))
        elif it == 'asistencia' and flanco:
            self.asist = not self.asist
        elif it == 'control' and flanco:
            self.control = 'relativo' if self.control == 'cancha' else 'cancha'
        elif it == 'calibrar IMU' and flanco and dx > 0:
            return True
        return False

    # Robot
    def _pct(self):
        return self.cfg['nivel_pct'][min(self.nivel, N_NIVELES - 1)]

    def _mezcla(self, x, y):
        x_ef = x * (127 * 100 - self.cfg['kv_giro'] * abs(y)) / (127 * 100)
        l, r = y + x_ef, y - x_ef
        m = max(abs(l), abs(r))
        if m > 127:
            l, r = l * 127 / m, r * 127 / m
        k = MV_MAX / 127 * self._pct() / 100
        return l * k, r * k

    def _cancha(self, x, y, yaw, gz):
        mag = min(math.hypot(x, y), 127.0)
        if mag < 1.0:
            return 0.0, 0.0
        sp_yaw = math.degrees(math.atan2(-x, y))   # arriba es yaw 0, derecha es -90
        e = envolver(sp_yaw - yaw)
        if not self.reversa and abs(e) > self.cfg['e_rev_on']:
            self.reversa = True
        if self.reversa and abs(e) < self.cfg['e_rev_off']:
            self.reversa = False
        if self.reversa:
            e = envolver(e + 180.0)
        mv_turn = self.cfg['kp_rumbo'] * e - self.cfg['kd_rumbo'] * gz
        v = mag / 127 * MV_MAX * max(0.0, math.cos(math.radians(e)))
        if self.reversa:
            v = -v
        l, r = v - mv_turn, v + mv_turn
        m = max(abs(l), abs(r))
        if m > MV_MAX:
            l, r = l * MV_MAX / m, r * MV_MAX / m
        return l * self._pct() / 100, r * self._pct() / 100

    def _ciclo(self, x, y, imu):
        calibrada = imu.calibrado
        self.en_cancha = self.control == 'cancha' and calibrada
        if self.en_cancha:
            sp = list(self._cancha(x, y, imu.yaw, imu.gz))
        else:
            self.reversa = False
            sp = list(self._mezcla(x, y))
        # Asistencia de rumbo en relativo, solo con Y distinta de cero y X en zona muerta
        self.asist_activa = self.asist and calibrada and not self.en_cancha and y != 0 and x == 0
        if self.asist_activa:
            if self.sp_yaw is None:
                self.sp_yaw = imu.yaw
            e = envolver(self.sp_yaw - imu.yaw)
            mv_turn = self.cfg['kp_rumbo'] * e - self.cfg['kd_rumbo'] * imu.gz
            sp = [sp[0] - mv_turn, sp[1] + mv_turn]
        else:
            self.sp_yaw = None
        paso = self.cfg['paso_rampa']
        for i in range(2):
            sp[i] = max(-MV_MAX, min(MV_MAX, sp[i]))
            self.mv[i] += max(-paso, min(paso, sp[i] - self.mv[i]))

    def actualizar(self, dt, up, down, x, y, imu):
        """x e y del joystick en -127 a 127. Devuelve (mv_l, mv_r, t_kick ms o 0, calibrar)."""
        self.t += dt
        self._combo(up, down)
        up_corto, down_corto = self._cortos(up, down)
        golpe = self._juego(up, down)
        cal = self._menu(x, y, up_corto, down_corto) if self.menu else False
        self.up_ant, self.down_ant = up, down
        if self.menu:
            x = y = 0                     # en el menú el robot queda quieto
        self.acum += dt
        while self.acum >= T_CICLO:
            self._ciclo(x, y, imu)
            self.acum -= T_CICLO
        return self.mv[0], self.mv[1], golpe, cal

    def flags(self):
        return (1 if self.asist_activa else 0) | 2

    def texto(self, imu):
        """Panel tipo OLED."""
        est_imu = 'calibrando' if imu.calibrando else ('calibrada' if imu.calibrado else 'sin calibrar')
        val = {
            't_kick': '%d ms' % self.t_kick,
            'nivel': '%d, %d %%' % (self.nivel, self._pct()),
            'asistencia': 'si' if self.asist else 'no',
            'control': self.control,
            'calibrar IMU': est_imu,
        }
        if self.menu:
            filas = ['MENU, J y K juntos 1 s sale']
            for i, it in enumerate(ITEMS):
                filas.append('%s %s   %s' % ('>' if i == self.item else '  ', it, val[it]))
            return '\n'.join(filas)
        ctrl = 'cancha' if self.en_cancha else 'relativo'
        return 'Mando  nivel %s   t_kick %s\ncontrol %s   IMU %s   yaw %+.1f' % (
            val['nivel'], val['t_kick'], ctrl, est_imu, imu.yaw)
