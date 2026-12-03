"""Simulador 3D de Robofut 2026.

Uso
  py simulador.py                                   abre la ventana de inicio
  py simulador.py --puerto COM5                     PCB real en modo robot_sim
  py simulador.py --ble Robofut                     mando real por BLE, nombre o dirección
  py simulador.py --teclado                         sin serial
"""
import argparse
import math
import os
import sys

import yaml
from panda3d.core import loadPrcFileData

loadPrcFileData('', 'window-title Robofut 2026 simulador\n'
                    'win-size 1280 760\n'
                    'framebuffer-multisample 1\n'
                    'multisamples 4\n'
                    'sync-video 1\n')

from direct.showbase.ShowBase import ShowBase  # noqa: E402
from panda3d.core import (ClockObject, KeyboardButton, AntialiasAttrib, AmbientLight,  # noqa: E402
                          DirectionalLight, Vec3)

from fisica import Mundo, Robot, Balon  # noqa: E402
from imu_sim import ImuSim  # noqa: E402
from ia import Ia  # noqa: E402
from partido import Partido, Practica  # noqa: E402
from graficos import Camara, Hud  # noqa: E402
from mando_virtual import MandoVirtual  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(__file__))


def cargar_config(ruta):
    with open(ruta, encoding='utf-8') as f:
        return yaml.safe_load(f)


class Simulador(ShowBase):
    def __init__(self, args, cfg):
        ShowBase.__init__(self)
        self.args = args
        self.cfg = cfg
        self.disableMouse()
        self.setBackgroundColor(0.1, 0.11, 0.13, 1)
        self.render.setShaderAuto()
        self.render.setAntialias(AntialiasAttrib.MAuto)
        amb = AmbientLight('amb')
        amb.setColor((0.45, 0.45, 0.5, 1))
        self.render.setLight(self.render.attachNewNode(amb))
        sol = DirectionalLight('sol')
        sol.setColor((0.8, 0.8, 0.75, 1))
        np_sol = self.render.attachNewNode(sol)
        np_sol.setHpr(30, -60, 0)
        self.render.setLight(np_sol)

        self.dt_f = 1.0 / cfg['sim']['physics_hz']
        self.mundo = Mundo(self.render, cfg, args.libre)
        ruta_modelo = os.path.join(AQUI, cfg['robot']['modelo']) if cfg['robot'].get('modelo') else None
        if ruta_modelo and not os.path.isfile(ruta_modelo):
            print('no existe %s, se dibuja el robot con cajas. Genéralo con convertir_step.py' % ruta_modelo)
            ruta_modelo = None
        self.jugador = Robot(self.mundo, cfg, 'jugador', (0.15, 0.35, 0.9, 1), ruta_modelo)
        # En modo libre no hay rival
        self.rival = None if args.libre else Robot(self.mundo, cfg, 'rival', (0.9, 0.2, 0.2, 1))
        self.balon = Balon(self.mundo, cfg)
        self.imu = ImuSim(cfg['imu'])
        self.ia = None
        if self.rival and cfg['ia']['activa'] and not args.sin_ia:
            self.ia = Ia(cfg['ia'], cfg['robot'], cfg['cancha'], self.balon.r)
        if args.libre:
            self.partido = Practica(cfg['cancha'])
        else:
            self.partido = Partido(dict(cfg['partido'], largo=cfg['cancha']['largo']))

        self.enlace = None
        if args.puerto:
            from enlace import Enlace
            self.enlace = Enlace(args.puerto, args.baud, cfg['enlace'], lambda: self.imu.linea,
                                 args.ver_logs)

        self.ble = None
        if args.ble:
            from enlace_ble import EnlaceBle
            self.ble = EnlaceBle(args.ble, args.ver_logs)

        # Estado del jugador para el HUD, mismo formato que la línea S
        self.s = dict(seq=0, mv_l=0, mv_r=0, flags=0, level=0)
        self.mando = MandoVirtual(cfg['teclado']) if (args.teclado or args.ble) else None
        self.mv_rival = (0.0, 0.0)
        self.t_sim = 0.0
        self.acum = 0.0
        self.pausa = False
        self.v_prev = Vec3(0)

        self.camara = Camara(self, cfg, args.vista, args.libre)
        self.hud = Hud(self)
        self.accept('escape', self.salir)
        self.accept('p', self.alternar_pausa)
        self.accept('e', self.hud.alternar)
        self.accept('r', self.reset_posiciones)
        self.accept('n', self.partido.reiniciar)
        self.taskMgr.add(self.tarea, 'simulacion')

    def salir(self):
        if self.enlace:
            self.enlace.cerrar()
        if self.ble:
            self.ble.cerrar()
        sys.exit(0)

    def alternar_pausa(self):
        self.pausa = not self.pausa

    def reset_posiciones(self):
        lj = self.partido.lado_j
        x = self.cfg['partido']['x_saque']
        self.jugador.colocar(lj * x, 0, 0 if lj < 0 else 180)
        if self.rival:
            self.rival.colocar(-lj * x, 0, 180 if lj < 0 else 0)
        self.balon.colocar(0, 0)
        self.v_prev = Vec3(0)

    # Órdenes del jugador
    def mando_teclado(self, dt):
        if self.ble:
            # Mando real por BLE. Sin datos recientes se comporta como joystick al centro y sin botones
            m_ble, edad = self.ble.ultimo_m()
            if m_ble is None or edad > self.cfg['enlace']['timeout_s']:
                x = y = 0
                up = down = False
            else:
                x, y, up, down = m_ble['x'], m_ble['y'], m_ble['up'], m_ble['down']
        else:
            mw = self.mouseWatcherNode
            abajo = mw.isButtonDown
            y = (abajo(KeyboardButton.up()) or abajo(KeyboardButton.asciiKey('w'))) - \
                (abajo(KeyboardButton.down()) or abajo(KeyboardButton.asciiKey('s')))
            x = (abajo(KeyboardButton.right()) or abajo(KeyboardButton.asciiKey('d'))) - \
                (abajo(KeyboardButton.left()) or abajo(KeyboardButton.asciiKey('a')))
            x, y = x * 127, y * 127
            # J es UP y K es DOWN del mando real
            up = abajo(KeyboardButton.asciiKey('j')) or abajo(KeyboardButton.space())
            down = abajo(KeyboardButton.asciiKey('k'))
        m = self.mando
        mv_l, mv_r, golpe, cal = m.actualizar(dt, up, down, x, y, self.imu)
        if golpe:
            self.jugador.pateador.golpe(golpe)
        if cal:
            self.imu.calibrar()
        self.s = dict(seq=0, mv_l=int(mv_l), mv_r=int(mv_r), flags=m.flags(), level=m.nivel)
        return mv_l, mv_r

    def mando_serial(self):
        while not self.enlace.eventos.empty():
            ev = self.enlace.eventos.get()
            if ev[0] == 'K':
                self.jugador.pateador.golpe(ev[1])
            elif ev[0] == 'C':
                self.imu.calibrar()
        s, edad = self.enlace.ultimo_s()
        if s is None or edad > self.cfg['enlace']['timeout_s']:
            self.s = dict(self.s, mv_l=0, mv_r=0)
            return 0.0, 0.0
        self.s = s
        return float(s['mv_l']), float(s['mv_r'])

    # Bucle
    def paso_fisica(self, dt, mv_j):
        self.jugador.paso(dt, *mv_j)
        if self.rival:
            self.rival.paso(dt, *self.mv_rival)
        self.balon.paso(dt)
        self.jugador.contacto_placa(self.balon)
        if self.rival:
            self.rival.contacto_placa(self.balon)
        self.mundo.paso(dt)
        v = self.jugador.nodo.getLinearVelocity()
        a = (v - self.v_prev) / dt
        self.v_prev = Vec3(v)
        self.imu.paso(dt, self.jugador.wz(), a.x, a.y, self.jugador.psi())
        self.t_sim += dt

    def tarea(self, task):
        dt = min(ClockObject.getGlobalClock().getDt(), 0.1)
        mv_j = self.mando_teclado(dt) if self.mando else self.mando_serial()

        pb = self.balon.np.getPos()
        corre = self.partido.actualizar(0.0 if self.pausa else dt, pb.x, pb.y, self.balon.r)
        if self.partido.pedir_reset:
            self.partido.pedir_reset = False
            self.reset_posiciones()
        if getattr(self.partido, 'pedir_balon', False):
            self.partido.pedir_balon = False
            # El balón vuelve al centro, o a un lado si el robot está ahí
            px, py = self.jugador.pos()
            self.balon.colocar(0, 0 if math.hypot(px, py) > 0.2 else (0.3 if py < 0 else -0.3))

        if corre and not self.pausa:
            if self.ia:
                ml, mr, tk = self.ia.control(self.rival, self.balon,
                                             self.partido.x_meta(rival=True), self.t_sim, dt)
                self.mv_rival = (ml, mr)
                if tk:
                    self.rival.pateador.golpe(tk)
            self.acum += dt
            n = 0
            while self.acum >= self.dt_f and n < 200:
                self.paso_fisica(self.dt_f, mv_j)
                self.acum -= self.dt_f
                n += 1
        else:
            # Física detenida, la IMU sigue mandando y calibrando
            self.acum = 0.0
            self.imu.paso(dt, 0.0, 0.0, 0.0, self.jugador.psi())

        self.jugador.actualizar_visual()
        if self.rival:
            self.rival.actualizar_visual()
        self.camara.actualizar(self.partido.lado_j)
        self.actualizar_hud()
        return task.cont

    def actualizar_hud(self):
        s = self.s
        fl = s['flags']
        imu = self.imu
        estado_imu = 'calibrando' if imu.calibrando else ('calibrada' if imu.calibrado else 'sin calibrar')
        lineas = [
            'yaw  %+7.2f grados   gz %+6.1f grados/s' % (imu.yaw, imu.gz),
            'IMU  %s' % estado_imu,
            'mv_l %+5d   mv_r %+5d   nivel %d' % (s['mv_l'], s['mv_r'], s['level']),
            'asistencia  %s' % ('activa' if fl & 1 else 'apagada'),
            'enlace mando  %s' % ('OK' if fl & 2 else 'sin enlace'),
            'failsafe  %s' % ('ACTIVO' if fl & 4 else 'no'),
            'golpe  %s' % ('en curso' if self.jugador.pateador.activo() else 'listo'),
        ]
        if self.enlace:
            e = self.enlace
            _, edad = e.ultimo_s()
            if not e.abierto:
                txt = 'serial %s cerrado, %s' % (self.args.puerto, e.error[:40])
            elif edad > self.cfg['enlace']['timeout_s']:
                txt = 'serial %s sin lineas S' % self.args.puerto
            else:
                txt = 'serial %s  %.0f Hz  seq %d' % (self.args.puerto, e.hz_s, s['seq'])
            lineas.append(txt)
            lineas.append('perdidas %d   malas %d' % (e.n_perdidas, e.n_malas))
            logs = '\n'.join(e.logs)
        elif self.ble:
            b = self.ble
            if not b.abierto:
                txt = 'BLE %s, %s %s' % (self.args.ble, b.estado, b.error[:40])
            else:
                txt = 'BLE %s  %.0f Hz' % (self.args.ble, b.hz_m)
            lineas.append(txt)
            lineas.append('perdidas %d   malas %d' % (b.n_perdidas, b.n_malas))
            logs = ''
        else:
            lineas.append('modo teclado')
            logs = ''
        aviso = 'PAUSA' if self.pausa else self.partido.aviso
        if self.args.libre:
            ayuda = 'E estadisticas   V vista   P pausa   R reinicia posiciones   N goles a cero   Esc salir'
        else:
            ayuda = 'E estadisticas   V vista   P pausa   R saque   N partido nuevo   Esc salir'
        if self.ble:
            ayuda = 'Mando real por BLE, UP y DOWN juntos 1 s menu\n' + ayuda
        elif self.args.teclado:
            ayuda = ('Flechas o WASD joystick   J o Espacio boton UP golpe   K boton DOWN nivel   '
                     'J y K juntos 1 s menu\n' + ayuda)
        mando = self.mando.texto(self.imu) if self.mando else ''
        self.hud.poner('\n'.join(lineas), self.partido.texto(), aviso, logs, ayuda,
                       ClockObject.getGlobalClock().getAverageFrameRate(), mando,
                       bool(self.mando and self.mando.menu))


def main():
    ap = argparse.ArgumentParser(description='Simulador Robofut 2026')
    ap.add_argument('--puerto', help='COMx o /dev/ttyACMx de la PCB en robot_sim')
    ap.add_argument('--baud', type=int, default=None)
    ap.add_argument('--ble', help='nombre o dirección del mando real por BLE')
    ap.add_argument('--teclado', action='store_true', help='modo sin serial')
    ap.add_argument('--config', default=os.path.join(AQUI, 'config.yaml'))
    ap.add_argument('--vista', choices=('orbital', 'planta'), default='orbital',
                    help='vista inicial, la tecla V alterna')
    ap.add_argument('--libre', action='store_true',
                    help='modo libre sin barrera ni rival, con una portería para practicar tiros')
    ap.add_argument('--sin-ia', action='store_true', help='rival quieto')
    ap.add_argument('--ver-logs', action='store_true', help='imprime en consola los logs # del robot')
    args = ap.parse_args()
    if not args.puerto and not args.teclado and not args.ble:
        # Sin argumentos se abre la ventana de inicio
        from lanzador import pedir_opciones
        if not pedir_opciones(args):
            return
    cfg = cargar_config(args.config)
    if args.baud is None:
        args.baud = cfg['enlace']['baud']
    Simulador(args, cfg).run()


if __name__ == '__main__':
    main()
