"""IA simple del robot rival. Se pone detrás del balón y lo empuja hacia la portería contraria."""
import math

from fisica import envolver


class Ia:
    def __init__(self, cfg, cfg_robot, cfg_cancha, r_balon):
        self.mv_max = cfg['mv_max']
        self.kv = cfg['kv']
        self.kw = cfg['kw']
        self.t_kick_ms = cfg['t_kick_ms']
        self.espera = cfg['espera_kick_s']
        self.lado = cfg_robot['lado']
        self.rb = r_balon
        self.t_ultimo = -1e9
        self.t_quieto = 0.0
        self.t_reversa = 0.0
        m = self.lado / 2 + 0.01
        self.x_lim = cfg_cancha['largo'] / 2 - m
        self.y_lim = cfg_cancha['ancho'] / 2 - m

    def _dentro(self, x, y):
        """Recorta un punto para que el robot quepa dentro de la cancha."""
        return max(-self.x_lim, min(self.x_lim, x)), max(-self.y_lim, min(self.y_lim, y))

    def control(self, robot, balon, x_meta, t, dt):
        """Devuelve (mv_l, mv_r, t_kick_ms). x_meta es la X de la portería que ataca."""
        px, py = robot.pos()
        psi = robot.psi()
        pb = balon.np.getPos()
        bx, by = pb.x, pb.y
        # Dirección del balón a la portería
        ux, uy = x_meta - bx, -by
        n = math.hypot(ux, uy) or 1.0
        ux, uy = ux / n, uy / n
        if abs(by) > self.y_lim - 0.02:
            # Balón junto a la barrera lateral, se empuja a lo largo de ella
            ux, uy = (1.0 if x_meta > bx else -1.0), 0.0
        elif abs(bx) > self.x_lim - 0.02 and abs(by) > 0.1:
            # Junto a la barrera de fondo, se saca hacia el centro
            ux, uy = 0.0, (-1.0 if by > 0 else 1.0)
        sep = self.lado / 2 + self.rb + 0.03
        atras = (bx - ux * sep, by - uy * sep)
        # Posición del robot respecto al balón sobre la línea a la portería
        rx, ry = px - bx, py - by
        proy = rx * ux + ry * uy
        lat = -rx * uy + ry * ux
        if proy > -0.02:
            # Está del lado equivocado, rodea el balón
            s = 1.0 if lat >= 0 else -1.0
            sp = self._dentro(bx - ux * 0.18 - uy * s * 0.15, by - uy * 0.18 + ux * s * 0.15)
        elif math.hypot(px - atras[0], py - atras[1]) > 0.05 and abs(lat) > 0.04:
            sp = self._dentro(*atras)
        else:
            sp = (x_meta, 0.0)
        # Si el punto quedó recortado por la barrera y ya llegó, avanza en la dirección de empuje
        if math.hypot(sp[0] - px, sp[1] - py) < 0.05:
            sp = self._dentro(bx + ux * 0.3, by + uy * 0.3)

        # Atorado, empuja sin avanzar. Retrocede un momento.
        v = robot.nodo.getLinearVelocity()
        if math.hypot(v.x, v.y) < 0.02:
            self.t_quieto += dt
        else:
            self.t_quieto = 0.0
        if self.t_quieto > 1.0:
            self.t_reversa = 0.5
            self.t_quieto = 0.0
        if self.t_reversa > 0:
            self.t_reversa -= dt
            return -0.6 * self.mv_max, -0.3 * self.mv_max, 0

        dx, dy = sp[0] - px, sp[1] - py
        dist = math.hypot(dx, dy)
        e = envolver(math.atan2(dy, dx) - psi)
        mv_v = min(self.kv * dist + 0.2 * self.mv_max, self.mv_max) * max(0.0, math.cos(e))
        mv_w = max(-self.mv_max, min(self.mv_max, self.kw * e))
        mv_l, mv_r = mv_v - mv_w, mv_v + mv_w
        k = max(1.0, abs(mv_l) / self.mv_max, abs(mv_r) / self.mv_max)
        mv_l, mv_r = mv_l / k, mv_r / k

        # Golpe si el balón está frente a la placa y apunta a la portería
        c, s_ = math.cos(psi), math.sin(psi)
        fx = (bx - px) * c + (by - py) * s_
        fy = -(bx - px) * s_ + (by - py) * c
        e_meta = envolver(math.atan2(-py, x_meta - px) - psi)
        t_kick = 0
        if (self.lado / 2 < fx < self.lado / 2 + self.rb + 0.03 and abs(fy) < 0.04
                and abs(e_meta) < math.radians(25) and t - self.t_ultimo > self.espera):
            t_kick = self.t_kick_ms
            self.t_ultimo = t
        return mv_l, mv_r, t_kick
