"""Marcador, tiempos y saques. Sin sanciones.

Tiempo muerto como en docs/Reglas_Robofut.pdf. Si el balón no se mueve en t_muerto,
se reinicia con saque al centro y ese tiempo no se descuenta.
"""
import math


class Partido:
    def __init__(self, cfg):
        self.cfg = cfg
        self.reiniciar()

    def reiniciar(self):
        self.goles = [0, 0]        # jugador, rival
        self.tiempo = 1
        self.t = self.cfg['t_tiempo']
        self.lado_j = -1           # el jugador defiende X negativa en el primer tiempo
        self.estado = 'juego'
        self.t_estado = 0.0
        self.aviso = ''
        self.pedir_reset = True
        self.ancla = (0.0, 0.0)
        self.t_quieto = 0.0

    def x_meta(self, rival):
        """X de la portería que ataca cada equipo."""
        l2 = self.cfg['largo'] / 2
        return self.lado_j * l2 if rival else -self.lado_j * l2

    def actualizar(self, dt, x_balon, y_balon, r_balon):
        """Avanza el reloj. Devuelve True si la física debe correr."""
        l2 = self.cfg['largo'] / 2
        if self.estado == 'juego':
            self.t -= dt
            if math.hypot(x_balon - self.ancla[0], y_balon - self.ancla[1]) > self.cfg['r_muerto']:
                self.ancla, self.t_quieto = (x_balon, y_balon), 0.0
            else:
                self.t_quieto += dt
            if 0 < self.cfg['t_muerto'] < self.t_quieto:
                self.t += self.t_quieto
                self.ancla, self.t_quieto = (0.0, 0.0), 0.0
                self.aviso = 'Tiempo muerto, saque al centro'
                self.estado, self.t_estado = 'muerto', self.cfg['t_pausa_gol']
            elif abs(x_balon) > l2 + r_balon:
                lado_gol = 1 if x_balon > 0 else -1
                anota_jugador = lado_gol != self.lado_j
                self.goles[0 if anota_jugador else 1] += 1
                self.aviso = 'GOL del jugador' if anota_jugador else 'GOL del rival'
                self.estado, self.t_estado = 'gol', self.cfg['t_pausa_gol']
            elif self.t <= 0:
                self.t = 0
                if self.tiempo == 1:
                    self.estado, self.t_estado = 'medio', self.cfg['t_medio']
                    self.aviso = 'Medio tiempo, cambio de cancha'
                else:
                    self.estado = 'fin'
                    self.aviso = 'Fin del partido, N para otro'
        elif self.estado == 'muerto':
            self.t_estado -= dt
            if self.t_estado <= 0:
                self.estado, self.aviso, self.pedir_reset = 'juego', '', True
        elif self.estado == 'gol':
            self.t_estado -= dt
            if self.t_estado <= 0:
                self.estado, self.aviso, self.pedir_reset = 'juego', '', True
                self.ancla, self.t_quieto = (0.0, 0.0), 0.0
        elif self.estado == 'medio':
            self.t_estado -= dt
            if self.t_estado <= 0:
                self.tiempo, self.t, self.lado_j = 2, self.cfg['t_tiempo'], 1
                self.estado, self.aviso, self.pedir_reset = 'juego', '', True
                self.ancla, self.t_quieto = (0.0, 0.0), 0.0
        return self.estado in ('juego', 'gol')

    def texto(self):
        m, s = divmod(int(self.t + 0.999), 60)
        return 'Jugador %d   %d:%02d  T%d   %d Rival' % (self.goles[0], m, s, self.tiempo, self.goles[1])
