"""Física del simulador. Cancha, balón, robot de tracción diferencial y pateador.

Convención. Mundo con Z arriba, X a lo largo de la cancha. Marco del robot con X hacia
adelante, Y hacia la izquierda. Yaw positivo antihorario visto desde arriba.
Bullet resuelve colisiones y la integración de los cuerpos. Las fuerzas de las llantas,
la rodadura del balón y el golpe del yugo se calculan aquí en cada paso.
"""
import math

import numpy as np
from panda3d.core import Vec3, Point3, TransformState
from panda3d.bullet import (BulletWorld, BulletPlaneShape, BulletBoxShape,
                            BulletSphereShape, BulletRigidBodyNode)

import graficos


def sat(v, lim):
    return max(-lim, min(lim, v))


def envolver(a):
    """Lleva un ángulo en radianes a [-pi, pi]."""
    return (a + math.pi) % (2.0 * math.pi) - math.pi


class Mundo:
    """Mundo de Bullet con suelo, barrera y porterías.

    En modo libre la barrera está en el borde del piso y solo está la portería de X positiva.
    """

    def __init__(self, render, cfg, libre=False):
        self.cfg = cfg
        c = cfg['cancha']
        self.world = BulletWorld()
        self.world.setGravity(Vec3(0, 0, -cfg['sim']['gravedad']))
        self.render = render

        # Suelo infinito
        nodo = BulletRigidBodyNode('suelo')
        nodo.addShape(BulletPlaneShape(Vec3(0, 0, 1), 0))
        nodo.setFriction(c['suelo_friccion'])
        nodo.setRestitution(c['suelo_restitucion'])
        render.attachNewNode(nodo)
        self.world.attachRigidBody(nodo)

        l, w = c['largo'], c['ancho']
        t, h = c['barrera_grueso'], c['barrera_alto']
        gw, gd = c['porteria_ancho'], c['porteria_fondo']
        gris = (0.85, 0.85, 0.88, 1)

        if libre:
            # Paredes en el borde del piso, lejos de la portería
            mx, my = c['libre_largo'] / 2, c['libre_ancho'] / 2
            for s in (-1, 1):
                self._caja(Point3(0, s * (my + t / 2), h / 2), (2 * mx + 2 * t, t, h), gris)
                self._caja(Point3(s * (mx + t / 2), 0, h / 2), (t, 2 * my, h), gris)
        else:
            # Barreras largas
            for s in (-1, 1):
                self._caja(Point3(0, s * (w / 2 + t / 2), h / 2), (l + 2 * t, t, h), gris)
            # Barreras de fondo con abertura de portería
            seg = (w - gw) / 2
            for sx in (-1, 1):
                for sy in (-1, 1):
                    self._caja(Point3(sx * (l / 2 + t / 2), sy * (gw / 2 + seg / 2), h / 2),
                               (t, seg, h), gris)
        # Porterías
        amarillo = (0.95, 0.8, 0.2, 1)
        for sx in ((1,) if libre else (-1, 1)):
            self._caja(Point3(sx * (l / 2 + gd + t / 2), 0, h / 2), (t, gw + 2 * t, h), amarillo)
            for sy in (-1, 1):
                self._caja(Point3(sx * (l / 2 + gd / 2), sy * (gw / 2 + t / 2), h / 2),
                           (gd, t, h), amarillo)

        graficos.dibujar_cancha(render, c, libre)

    def _caja(self, centro, tam, color):
        c = self.cfg['cancha']
        nodo = BulletRigidBodyNode('barrera')
        nodo.addShape(BulletBoxShape(Vec3(tam[0] / 2, tam[1] / 2, tam[2] / 2)))
        nodo.setFriction(c['barrera_friccion'])
        nodo.setRestitution(c['barrera_restitucion'])
        np = self.render.attachNewNode(nodo)
        np.setPos(centro)
        self.world.attachRigidBody(nodo)
        graficos.caja(*tam, color).reparentTo(np)

    def paso(self, dt):
        # max_substeps en 0 hace que Bullet dé exactamente un paso de dt
        self.world.doPhysics(dt, 0)


class Balon:
    def __init__(self, mundo, cfg):
        b = cfg['balon']
        self.r = b['diametro'] / 2
        self.m = b['masa']
        self.crr = b['crr']
        self.arrastre = b['arrastre']
        self.g = cfg['sim']['gravedad']
        self.nodo = BulletRigidBodyNode('balon')
        self.nodo.addShape(BulletSphereShape(self.r))
        self.nodo.setMass(self.m)
        self.nodo.setFriction(b['friccion'])
        self.nodo.setRestitution(b['restitucion'])
        self.nodo.setAngularDamping(b['amort_angular'])
        self.nodo.setDeactivationEnabled(False)
        self.nodo.setCcdMotionThreshold(self.r * 0.5)
        self.nodo.setCcdSweptSphereRadius(self.r * 0.9)
        self.np = mundo.render.attachNewNode(self.nodo)
        mundo.world.attachRigidBody(self.nodo)
        graficos.esfera(self.r, (1.0, 0.55, 0.1, 1), (1.0, 0.85, 0.2, 1)).reparentTo(self.np)

    def colocar(self, x, y):
        self.np.setPosHpr(x, y, self.r, 0, 0, 0)
        self.nodo.setLinearVelocity(Vec3(0))
        self.nodo.setAngularVelocity(Vec3(0))

    def paso(self, dt):
        """Rodadura y arrastre del aire."""
        p = self.np.getPos()
        v = self.nodo.getLinearVelocity()
        vxy = math.hypot(v.x, v.y)
        fx = fy = 0.0
        if p.z < self.r + 0.003 and vxy > 1e-4:
            f_rr = self.crr * self.m * self.g * math.tanh(vxy / 0.02)
            fx -= f_rr * v.x / vxy
            fy -= f_rr * v.y / vxy
        vv = v.length()
        fx -= self.arrastre * vv * v.x
        fy -= self.arrastre * vv * v.y
        self.nodo.applyCentralForce(Vec3(fx, fy, -self.arrastre * vv * v.z))


class Pateador:
    """Yugo escocés. La manivela gira mientras dura t_kick y frena al final.

    La extensión de la placa es carrera/2 * (1 - cos theta), así un t_kick largo
    da varios golpes como en el robot real. Si termina a media carrera, la placa queda ahí.
    """

    def __init__(self, cfg):
        k = cfg['pateador']
        self.carrera = k['carrera']
        self.w_nom = k['rpm'] * 2 * math.pi / 60
        self.tau = k['tau_arranque']
        self.t_max = k['t_kick_max_ms'] / 1000
        self.reset()

    def reset(self):
        self.theta = 0.0
        self.w = 0.0
        self.t_rest = 0.0

    def activo(self):
        return self.t_rest > 0

    def golpe(self, t_ms):
        """Inicia un golpe. Se ignora si ya hay uno en curso."""
        if self.activo():
            return False
        self.t_rest = min(max(t_ms, 0) / 1000, self.t_max)
        return self.t_rest > 0

    def alternar(self):
        """Motor encendido hasta el siguiente llamado, sin límite de tiempo. Al apagar frena."""
        self.t_rest = 0.0 if self.activo() else float('inf')

    def paso(self, dt):
        if self.t_rest > 0:
            self.w += (self.w_nom - self.w) * min(1.0, dt / self.tau)
            self.t_rest = max(0.0, self.t_rest - dt)
        else:
            self.w = 0.0  # freno
        self.theta = (self.theta + self.w * dt) % (2 * math.pi)

    @property
    def ext(self):
        return self.carrera / 2 * (1 - math.cos(self.theta))

    @property
    def vel(self):
        return self.carrera / 2 * math.sin(self.theta) * self.w


class Robot:
    """Robot de tracción diferencial con modelo de motor DC y agarre de llantas."""

    def __init__(self, mundo, cfg, nombre, color, modelo=None):
        """modelo es la ruta de una malla de convertir_step.py, solo dibujo."""
        rc, mc = cfg['robot'], cfg['motor']
        self.lado = rc['lado']
        self.alto = rc['alto']
        self.m = rc['masa']
        self.z0 = rc['holgura_suelo'] + self.alto / 2
        self.r = rc['rueda_radio']
        self.ruedas = [(rc['eje_x'], rc['trocha'] / 2), (rc['eje_x'], -rc['trocha'] / 2)]  # izq, der
        self.loca = (-(self.lado / 2 - 0.025), 0.0)
        g = cfg['sim']['gravedad']
        self.n_rueda = self.m * g * rc['carga_ruedas'] / 2
        self.n_loca = self.m * g * (1 - rc['carga_ruedas'])
        self.mu, self.cs, self.cy = rc['mu'], rc['cs'], rc['cy']
        self.crr_loca = rc['crr_loca']
        self.vbat, self.v_nom = mc['vbat'], mc['v_nom']
        self.tau_stall = mc['tau_stall']
        self.km = mc['tau_stall'] / (mc['rpm_libre'] * 2 * math.pi / 60)
        self.j = mc['j_rueda']
        self.tau_fric = mc['tau_fric']
        self.w = [0.0, 0.0]  # velocidad angular de cada rueda en rad/s
        self.pateador = Pateador(cfg)
        self.placa_ancho = cfg['pateador']['placa_ancho']
        self.e_placa = cfg['pateador']['restitucion']

        self.nodo = BulletRigidBodyNode(nombre)
        self.x_placa0 = self.lado / 2         # cara de la placa con el yugo retraído
        self.paleta_rot = False               # True con el STEP, la paleta gira en vez de deslizar
        if modelo:
            self._colision_step(modelo)
        else:
            self.nodo.addShape(BulletBoxShape(Vec3(self.lado / 2, self.lado / 2, self.alto / 2)))
        self.nodo.setMass(self.m)
        if rc.get('iz') and hasattr(self.nodo, 'setInertia'):
            self.nodo.setInertia(Vec3(rc['iz'], rc['iz'], rc['iz']))
        self.nodo.setLinearFactor(Vec3(1, 1, 0))   # movimiento plano
        self.nodo.setAngularFactor(Vec3(0, 0, 1))  # solo gira en Z
        self.nodo.setFriction(rc['friccion_contacto'])
        self.nodo.setRestitution(rc['restitucion'])
        self.nodo.setDeactivationEnabled(False)
        self.np = mundo.render.attachNewNode(self.nodo)
        mundo.world.attachRigidBody(self.nodo)
        if modelo:
            self.np_placa = graficos.modelo_step(self.np, self, modelo, color)
        else:
            self.np_placa = graficos.modelo_robot(self.np, self, cfg, color)

    def _colision_step(self, ruta):
        """Colisión del robot del STEP. La paleta es el fondo de la cavidad frontal.

        Un bloque trasero llega hasta la cara de la paleta retraída y dos paredes laterales
        forman la cavidad donde entra el balón. La paleta sale de ahí con el yugo y el
        golpe se resuelve en contacto_placa.
        """
        d = np.load(ruta)
        pal, car = d['paleta_v'], d['carroceria_v']
        self.x_placa0 = float(pal[:, 0].max())
        (self.piv_x, self.piv_z, self.pal_h0, self.pal_h1, self.pal_grueso,
         self.placa_ancho) = graficos.geometria_paleta(pal)
        self.paleta_rot = True
        x_atras, x_frente = float(car[:, 0].min()), float(car[:, 0].max())
        y_max = float(car[:, 1].max())
        pared = 0.010
        hz = self.alto / 2

        def caja_en(x0, x1, y0, y1):
            self.nodo.addShape(BulletBoxShape(Vec3((x1 - x0) / 2, (y1 - y0) / 2, hz)),
                               TransformState.makePos(Vec3((x0 + x1) / 2, (y0 + y1) / 2, 0)))
        caja_en(x_atras, self.x_placa0, -y_max, y_max)
        caja_en(self.x_placa0, x_frente, y_max - pared, y_max)
        caja_en(self.x_placa0, x_frente, -y_max, -y_max + pared)

    # Estado
    def pos(self):
        p = self.np.getPos()
        return p.x, p.y

    def psi(self):
        return math.radians(self.np.getH())

    def wz(self):
        return self.nodo.getAngularVelocity().z

    def colocar(self, x, y, h_deg):
        self.np.setPosHpr(x, y, self.z0, h_deg, 0, 0)
        self.nodo.setLinearVelocity(Vec3(0))
        self.nodo.setAngularVelocity(Vec3(0))
        self.w = [0.0, 0.0]
        self.pateador.reset()

    def paso(self, dt, mv_l, mv_r):
        psi = self.psi()
        c, s = math.cos(psi), math.sin(psi)
        v = self.nodo.getLinearVelocity()
        wz = self.wz()
        vbx = v.x * c + v.y * s       # velocidad en el marco del robot
        vby = -v.x * s + v.y * c
        f_bx = f_by = t_z = 0.0

        for i, mv in enumerate((mv_l, mv_r)):
            rx, ry = self.ruedas[i]
            vcx = vbx - wz * ry       # velocidad del punto de contacto
            vcy = vby + wz * rx
            u = sat(mv, 1000) / 1000 * self.vbat
            tau_v = self.tau_stall * u / self.v_nom
            tau_f = -self.tau_fric * math.tanh(self.w[i] / 0.5)
            # Rueda implícita para que sea estable con llantas rígidas
            w_new = (self.j * self.w[i] + dt * (tau_v + tau_f + self.cs * self.r * vcx)) / \
                    (self.j + dt * (self.km + self.cs * self.r * self.r))
            fx = self.cs * (w_new * self.r - vcx)
            fy = -self.cy * vcy
            f_max = self.mu * self.n_rueda
            mag = math.hypot(fx, fy)
            if mag > f_max:            # círculo de fricción, la llanta patina
                k = f_max / mag
                fx *= k
                fy *= k
                w_new = (self.j * self.w[i] + dt * (tau_v + tau_f - fx * self.r)) / \
                        (self.j + dt * self.km)
            self.w[i] = w_new
            f_bx += fx
            f_by += fy
            t_z += rx * fy - ry * fx

        # Rueda loca, solo rodadura opuesta a su velocidad
        rx, ry = self.loca
        vcx, vcy = vbx - wz * ry, vby + wz * rx
        vc = math.hypot(vcx, vcy)
        if vc > 1e-5:
            f = self.crr_loca * self.n_loca * math.tanh(vc / 0.01)
            fx, fy = -f * vcx / vc, -f * vcy / vc
            f_bx += fx
            f_by += fy
            t_z += rx * fy - ry * fx

        self.nodo.applyCentralForce(Vec3(f_bx * c - f_by * s, f_bx * s + f_by * c, 0))
        self.nodo.applyTorque(Vec3(0, 0, t_z))
        self.pateador.paso(dt)

    def contacto_placa(self, balon):
        """Golpe del yugo. La placa empuja al balón si está frente a ella."""
        k = self.pateador
        if self.paleta_rot:
            self._contacto_paleta(balon)
            return
        if k.ext < 1e-3:
            return
        px, py = self.pos()
        psi = self.psi()
        c, s = math.cos(psi), math.sin(psi)
        pb = balon.np.getPos()
        dx, dy = pb.x - px, pb.y - py
        bx = dx * c + dy * s
        by = -dx * s + dy * c
        x_placa = self.x_placa0 + k.ext
        if bx < self.x_placa0 or abs(by) > self.placa_ancho / 2 + balon.r * 0.5:
            return
        if bx - balon.r >= x_placa:
            return
        # Velocidad del balón relativa al punto de la placa, en X del robot
        v = self.nodo.getLinearVelocity()
        wz = self.wz()
        vb = balon.nodo.getLinearVelocity()
        vpx = v.x - wz * by * c - wz * bx * s   # v + w x r en el mundo, r = (bx, by) del robot
        vpy = v.y - wz * by * s + wz * bx * c
        v_rel = (vb.x - vpx) * c + (vb.y - vpy) * s
        # El balón no atraviesa la placa
        nx = x_placa + balon.r
        balon.np.setPos(px + nx * c - by * s, py + nx * s + by * c, pb.z)
        if v_rel < k.vel:
            dv = (k.vel - v_rel) * (1 + self.e_placa)
            balon.nodo.setLinearVelocity(Vec3(vb.x + dv * c, vb.y + dv * s, vb.z))
            # Reacción sobre el robot
            j = balon.m * dv
            self.nodo.applyCentralImpulse(Vec3(-j * c, -j * s, 0))

    def _contacto_paleta(self, balon):
        """Paleta que gira con el motor DC. Es un segmento en el plano vertical X, Z del robot,
        con pivote en los pasadores. El balón rebota contra él con la velocidad del punto de
        contacto y la restitución de la placa."""
        a = self.pateador.theta
        w = self.pateador.w
        px, pz = self.piv_x, self.piv_z
        sa, ca = math.sin(a), math.cos(a)
        # Extremos del segmento, un punto de alto h queda en (px + h sen a, pz + h cos a)
        ax, az = px + self.pal_h0 * sa, pz + self.pal_h0 * ca
        bx_, bz_ = px + self.pal_h1 * sa, pz + self.pal_h1 * ca
        psi = self.psi()
        c, s = math.cos(psi), math.sin(psi)
        p0 = self.np.getPos()
        pb = balon.np.getPos()
        dx, dy = pb.x - p0.x, pb.y - p0.y
        cx, cy = dx * c + dy * s, -dx * s + dy * c      # balón en el marco del robot
        cz = pb.z
        if abs(cy) > self.placa_ancho / 2 + balon.r * 0.3:
            return
        # Punto más cercano del segmento al centro del balón
        ex, ez = bx_ - ax, bz_ - az
        t = max(0.0, min(1.0, ((cx - ax) * ex + (cz - az) * ez) / (ex * ex + ez * ez)))
        qx, qz = ax + t * ex, az + t * ez
        nx, nz = cx - qx, cz - qz
        dist = math.hypot(nx, nz)
        rmin = balon.r + self.pal_grueso / 2
        if dist >= rmin:
            return
        if dist < 1e-6:
            nx, nz, dist = 1.0, 0.0, 1.0
        nx, nz = nx / dist, nz / dist
        # El balón sale de la paleta
        cx, cz = qx + nx * rmin, qz + nz * rmin
        balon.np.setPos(p0.x + cx * c - cy * s, p0.y + cx * s + cy * c, cz)
        # Velocidades en el marco del robot, X y Z
        v = self.nodo.getLinearVelocity()
        vb = balon.nodo.getLinearVelocity()
        vr_x = v.x * c + v.y * s
        vbx = vb.x * c + vb.y * s
        vby = -vb.x * s + vb.y * c
        vpx = vr_x + w * (qz - pz)            # punto de la paleta, gira con w y viaja con el robot
        vpz = -w * (qx - px)
        v_rel = (vbx - vpx) * nx + (vb.z - vpz) * nz
        if v_rel < 0:
            dv = -(1 + self.e_placa) * v_rel
            vbx += dv * nx
            vz = vb.z + dv * nz
            balon.nodo.setLinearVelocity(Vec3(vbx * c - vby * s, vbx * s + vby * c, vz))
            # Reacción sobre el robot, solo en el plano
            j = balon.m * dv * nx
            self.nodo.applyCentralImpulse(Vec3(-j * c, -j * s, 0))

    def actualizar_visual(self):
        if self.paleta_rot:
            self.np_placa.setR(math.degrees(self.pateador.theta))
            return
        self.np_placa.setX(self.lado / 2 + self.pateador.ext - self.np_placa.getPythonTag('grueso') / 2)
