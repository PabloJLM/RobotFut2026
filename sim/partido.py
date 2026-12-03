"""Campo libre. Sin reloj de partido ni rival, cuenta los goles en la portería de X positiva."""


class Practica:
    """Campo libre. Cuenta los goles en la única portería, la de X positiva.

    Tras un gol el balón vuelve al centro y el robot se queda donde está.
    """

    def __init__(self, cfg):
        self.cfg = cfg
        self.lado_j = -1           # el jugador ataca hacia X positiva
        self.reiniciar()

    def reiniciar(self):
        self.goles = 0
        self.t = 0.0
        self.estado = 'juego'
        self.t_estado = 0.0
        self.aviso = ''
        self.pedir_reset = True
        self.pedir_balon = False

    def x_meta(self, rival):
        return self.cfg['largo'] / 2

    def actualizar(self, dt, x_balon, y_balon, r_balon):
        l2 = self.cfg['largo'] / 2
        self.t += dt
        if self.estado == 'juego':
            dentro = (l2 + r_balon < x_balon < l2 + self.cfg['porteria_fondo'] + r_balon
                      and abs(y_balon) < self.cfg['porteria_ancho'] / 2)
            if dentro:
                self.goles += 1
                self.aviso = 'GOL'
                self.estado, self.t_estado = 'gol', 1.5
        elif self.estado == 'gol':
            self.t_estado -= dt
            if self.t_estado <= 0:
                self.estado, self.aviso, self.pedir_balon = 'juego', '', True
        return True

    def texto(self):
        m, s = divmod(int(self.t), 60)
        return 'Modo libre   goles %d   %d:%02d' % (self.goles, m, s)
