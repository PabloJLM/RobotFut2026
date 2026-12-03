"""Geometría procedural, cámara y HUD. Sin modelos externos."""
import math
import os

import numpy as np
from panda3d.core import (GeomVertexFormat, GeomVertexData, GeomVertexWriter, GeomTriangles,
                          Geom, GeomNode, NodePath, LineSegs, TextNode, Point3,
                          OrthographicLens)
from direct.gui.OnscreenText import OnscreenText


def _malla(nombre, verts, tris):
    """verts es una lista de (pos, normal, color) y tris de índices."""
    vd = GeomVertexData(nombre, GeomVertexFormat.getV3n3c4(), Geom.UHStatic)
    vd.setNumRows(len(verts))
    wp = GeomVertexWriter(vd, 'vertex')
    wn = GeomVertexWriter(vd, 'normal')
    wc = GeomVertexWriter(vd, 'color')
    for p, n, c in verts:
        wp.addData3(*p)
        wn.addData3(*n)
        wc.addData4(*c)
    gt = GeomTriangles(Geom.UHStatic)
    for a, b, c in tris:
        gt.addVertices(a, b, c)
    g = Geom(vd)
    g.addPrimitive(gt)
    gn = GeomNode(nombre)
    gn.addGeom(g)
    return NodePath(gn)


def caja(sx, sy, sz, color):
    h = (sx / 2, sy / 2, sz / 2)
    caras = [((1, 0, 0), (0, 1, 0), (0, 0, 1)), ((-1, 0, 0), (0, 0, 1), (0, 1, 0)),
             ((0, 1, 0), (0, 0, 1), (1, 0, 0)), ((0, -1, 0), (1, 0, 0), (0, 0, 1)),
             ((0, 0, 1), (1, 0, 0), (0, 1, 0)), ((0, 0, -1), (0, 1, 0), (1, 0, 0))]
    verts, tris = [], []
    for n, u, v in caras:
        base = len(verts)
        for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            p = tuple((n[k] + su * u[k] + sv * v[k]) * h[k] for k in range(3))
            verts.append((p, n, color))
        tris += [(base, base + 1, base + 2), (base, base + 2, base + 3)]
    return _malla('caja', verts, tris)


def esfera(r, color1, color2, n_lon=24, n_lat=14):
    """Esfera con gajos de dos colores para ver cómo rueda."""
    verts, tris = [], []
    for i in range(n_lat + 1):
        th = math.pi * i / n_lat
        for j in range(n_lon + 1):
            ph = 2 * math.pi * j / n_lon
            n = (math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph), math.cos(th))
            col = color1 if (j // 3) % 2 == 0 else color2
            verts.append((tuple(r * k for k in n), n, col))
    w = n_lon + 1
    for i in range(n_lat):
        for j in range(n_lon):
            a, b = i * w + j, i * w + j + 1
            c, d = (i + 1) * w + j, (i + 1) * w + j + 1
            tris += [(a, c, d), (a, d, b)]
    return _malla('esfera', verts, tris)


def cilindro(r, ancho, color, n=20):
    """Cilindro con eje en Y."""
    verts, tris = [], []
    for j in range(n + 1):
        a = 2 * math.pi * j / n
        nx, nz = math.cos(a), math.sin(a)
        verts.append(((r * nx, -ancho / 2, r * nz), (nx, 0, nz), color))
        verts.append(((r * nx, ancho / 2, r * nz), (nx, 0, nz), color))
    for j in range(n):
        a = 2 * j
        tris += [(a, a + 3, a + 2), (a, a + 1, a + 3)]
    for sy in (-1, 1):
        c = len(verts)
        verts.append(((0, sy * ancho / 2, 0), (0, sy, 0), color))
        for j in range(n + 1):
            a = 2 * math.pi * j / n
            verts.append(((r * math.cos(a), sy * ancho / 2, r * math.sin(a)), (0, sy, 0), color))
        for j in range(n):
            if sy > 0:
                tris.append((c, c + 2 + j, c + 1 + j))
            else:
                tris.append((c, c + 1 + j, c + 2 + j))
    return _malla('cilindro', verts, tris)


def dibujar_cancha(render, c, libre=False):
    l, w = c['largo'], c['ancho']
    gd, gw = c['porteria_fondo'], c['porteria_ancho']
    t = c['barrera_grueso']
    # Piso exterior y césped. En libre el piso es grande y la barrera está en su borde.
    if libre:
        piso = caja(c['libre_largo'], c['libre_ancho'], 0.01, (0.1, 0.42, 0.14, 1))
    else:
        piso = caja(l + 2 * gd + 0.6, w + 0.6, 0.01, (0.25, 0.25, 0.27, 1))
    piso.reparentTo(render)
    piso.setZ(-0.008)
    cesped = caja(l + 2 * gd + 2 * t, w, 0.002, (0.13, 0.55, 0.18, 1))
    cesped.reparentTo(render)
    cesped.setZ(-0.0009)

    ls = LineSegs('lineas')
    ls.setThickness(2.0)
    ls.setColor(1, 1, 1, 1)
    z = 0.0006

    def rect(x0, y0, x1, y1):
        ls.moveTo(x0, y0, z)
        for p in ((x1, y0), (x1, y1), (x0, y1), (x0, y0)):
            ls.drawTo(p[0], p[1], z)

    rect(-l / 2, -w / 2, l / 2, w / 2)
    ls.moveTo(0, -w / 2, z)
    ls.drawTo(0, w / 2, z)
    r = 0.15
    ls.moveTo(r, 0, z)
    for k in range(1, 65):
        a = 2 * math.pi * k / 64
        ls.drawTo(r * math.cos(a), r * math.sin(a), z)
    al, aw = c['area_largo'], c['area_ancho']
    for s in (-1, 1):
        rect(s * l / 2, -aw / 2, s * (l / 2 - al), aw / 2)
    render.attachNewNode(ls.create())


def malla_npz(nombre, v, f, color):
    """Malla con sombreado plano a partir de vértices y triángulos de numpy."""
    tri = v[f]                                   # (n, 3, 3)
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    verts = [(tuple(tri[i, j]), tuple(n[i]), color) for i in range(len(f)) for j in range(3)]
    nodo = _malla(nombre, verts, [(3 * i, 3 * i + 1, 3 * i + 2) for i in range(len(f))])
    nodo.setTwoSided(True)
    return nodo


def geometria_paleta(paleta_v):
    """Datos de la paleta del STEP en el marco del robot, con Z desde el piso.

    El eje es horizontal a lo ancho del robot, por los dos pasadores que trae el STEP a los
    lados. Devuelve el pivote (x, z), los extremos de la paleta a lo largo de su alto respecto
    al pivote (h0, h1), el grueso y el ancho.
    """
    pasadores = paleta_v[np.abs(paleta_v[:, 1]) > 0.047]
    px = float(pasadores[:, 0].min() + pasadores[:, 0].max()) / 2
    pz = float(pasadores[:, 2].min() + pasadores[:, 2].max()) / 2
    h0, h1 = float(paleta_v[:, 2].min()) - pz, float(paleta_v[:, 2].max()) - pz
    grueso = float(paleta_v[:, 0].max() - paleta_v[:, 0].min())
    ancho = float(paleta_v[:, 1].max() - paleta_v[:, 1].min())
    return px, pz, h0, h1, grueso, ancho


def modelo_step(np_robot, robot, ruta, color):
    """Dibuja el robot con la malla de convertir_step.py y devuelve el nodo que gira con la paleta.

    La malla trae el centro del robot en X=0 y el piso en Z=0, así que se baja z0.
    La paleta cuelga de un nodo en su pivote, y robot.actualizar_visual le da el giro.
    """
    d = np.load(ruta)
    colores = {'carroceria': color, 'electronica': (0.05, 0.35, 0.15, 1),
               'paleta': (0.75, 0.75, 0.8, 1)}
    raiz = np_robot.attachNewNode('modelo')
    raiz.setZ(-robot.z0)
    px, pz = geometria_paleta(d['paleta_v'])[:2]
    pivote = raiz.attachNewNode('pivote_paleta')
    pivote.setPos(px, 0, pz)
    for nombre, c in colores.items():
        m = malla_npz(nombre, d[nombre + '_v'], d[nombre + '_f'], c)
        if nombre == 'paleta':
            m.reparentTo(pivote)
            m.setPos(-px, 0, -pz)
        else:
            m.reparentTo(raiz)
    return pivote


def modelo_robot(np, robot, cfg, color):
    """Dibuja el robot como hijo de np y devuelve el nodo de la placa del yugo."""
    l, h = robot.lado, robot.alto
    cuerpo = caja(l * 0.98, l * 0.98, h * 0.98, color)
    cuerpo.reparentTo(np)
    # Franja blanca adelante para ver el rumbo
    marca = caja(0.03, l * 0.7, 0.004, (1, 1, 1, 1))
    marca.reparentTo(np)
    marca.setPos(l / 2 - 0.03, 0, h / 2 + 0.002)
    flecha = caja(0.08, 0.02, 0.004, (1, 1, 1, 1))
    flecha.reparentTo(np)
    flecha.setPos(0.02, 0, h / 2 + 0.002)
    # Llantas, solo dibujo
    r = robot.r
    for rx, ry in robot.ruedas:
        ll = cilindro(r, 0.025, (0.1, 0.1, 0.1, 1))
        ll.reparentTo(np)
        ll.setPos(rx, ry, r - robot.z0)
    k = cfg['pateador']
    placa = caja(k['placa_grueso'], k['placa_ancho'], h * 0.6, (0.7, 0.7, 0.75, 1))
    placa.reparentTo(np)
    placa.setPythonTag('grueso', k['placa_grueso'])
    placa.setPos(l / 2 - k['placa_grueso'] / 2, 0, -h * 0.1)
    return placa


class Camara:
    """Vista orbital en perspectiva y vista en planta ortogonal desde arriba. Tecla V alterna."""

    def __init__(self, base, cfg, vista='orbital', libre=False):
        self.base = base
        self.h = -90.0
        self.p = 40.0
        self.d = 4.2 if libre else 2.1
        self.planta = vista == 'planta'
        self.k_planta = 1.0      # zoom de la planta
        self.arrastre = None
        c = cfg['cancha']
        # Área que debe caber en la planta, cancha con porterías y un margen
        if libre:
            # En libre la planta muestra todo el mapa
            self.ancho_planta = c['libre_largo'] + 0.2
            self.alto_planta = c['libre_ancho'] + 0.1
        else:
            self.ancho_planta = c['largo'] + 2 * c['porteria_fondo'] + 0.1
            self.alto_planta = c['ancho'] + 0.1
        self.lente_persp = base.camLens
        self.lente_persp.setFov(50)
        self.lente_persp.setNearFar(0.05, 50)
        self.lente_orto = OrthographicLens()
        self.lente_orto.setNearFar(0.01, 10)
        self._poner_lente()
        base.accept('v', self.alternar)
        base.accept('wheel_up', self.zoom, [0.9])
        base.accept('wheel_down', self.zoom, [1.1])
        base.accept('mouse1', self.iniciar)
        base.accept('mouse1-up', self.soltar)

    def _poner_lente(self):
        self.base.cam.node().setLens(self.lente_orto if self.planta else self.lente_persp)

    def alternar(self):
        self.planta = not self.planta
        self._poner_lente()

    def zoom(self, k):
        if self.planta:
            self.k_planta = min(3, max(0.3, self.k_planta * k))
        else:
            self.d = min(8, max(0.3, self.d * k))

    def iniciar(self):
        mw = self.base.mouseWatcherNode
        if mw.hasMouse():
            self.arrastre = (mw.getMouseX(), mw.getMouseY())

    def soltar(self):
        self.arrastre = None

    def actualizar(self, lado_j=-1):
        """lado_j es el lado de la cancha que defiende el jugador, -1 en X negativa."""
        cam = self.base.camera
        mw = self.base.mouseWatcherNode
        if self.planta:
            # Cancha vertical con la portería propia abajo, el jugador ataca hacia arriba.
            # La película sigue la proporción de la ventana para que la cancha no se deforme.
            a = self.base.getAspectRatio() or 1.0
            w = max(self.alto_planta, self.ancho_planta * a) * self.k_planta
            self.lente_orto.setFilmSize(w, w / a)
            cam.setPos(0, 0, 3)
            cam.setHpr(90 * lado_j, -90, 0)
            return
        if self.arrastre and mw.hasMouse():
            mx, my = mw.getMouseX(), mw.getMouseY()
            self.h -= (mx - self.arrastre[0]) * 120
            self.p = min(89, max(5, self.p - (my - self.arrastre[1]) * 80))
            self.arrastre = (mx, my)
        h, p = math.radians(self.h), math.radians(self.p)
        cam.setPos(self.d * math.cos(p) * math.cos(h), self.d * math.cos(p) * math.sin(h),
                   self.d * math.sin(p))
        cam.lookAt(Point3(0, 0, 0))


class Hud:
    """Marcador, avisos y ayuda de teclas siempre visibles. Estadísticas, logs, fps y panel del mando salen con E."""

    def __init__(self, base):
        self.ver_stats = False
        kw = dict(fg=(1, 1, 1, 1), shadow=(0, 0, 0, 0.8), mayChange=True, parent=base.a2dTopLeft)
        self.izq = OnscreenText(text='', pos=(0.05, -0.08), scale=0.045, align=TextNode.ALeft, **kw)
        kw['parent'] = base.a2dTopCenter
        self.centro = OnscreenText(text='', pos=(0, -0.1), scale=0.075, align=TextNode.ACenter, **kw)
        self.aviso = OnscreenText(text='', pos=(0, -0.2), scale=0.06, align=TextNode.ACenter, **kw)
        kw['parent'] = base.a2dTopRight
        self.fps = OnscreenText(text='', pos=(-0.05, -0.08), scale=0.045, align=TextNode.ARight, **kw)
        kw['parent'] = base.a2dBottomLeft
        self.logs = OnscreenText(text='', pos=(0.05, 0.3), scale=0.038, align=TextNode.ALeft, **kw)
        kw['parent'] = base.a2dLeftCenter
        self.mando = OnscreenText(text='', pos=(0.05, 0.12), scale=0.042, align=TextNode.ALeft,
                                  bg=(0, 0, 0, 0.55), **kw)
        kw['parent'] = base.a2dBottomRight
        self.ayuda = OnscreenText(text='', pos=(-0.05, 0.05), scale=0.035, align=TextNode.ARight, **kw)

    def alternar(self):
        self.ver_stats = not self.ver_stats

    def poner(self, izq, centro, aviso, logs, ayuda, fps, mando='', menu=False):
        fps_txt = '%.0f fps' % fps
        if not self.ver_stats:
            # Quedan marcador, avisos y ayuda. El panel del mando sale si está el menú abierto
            izq = logs = fps_txt = ''
            if not menu:
                mando = ''
        for obj, txt in ((self.izq, izq), (self.centro, centro), (self.aviso, aviso),
                         (self.logs, logs), (self.ayuda, ayuda), (self.fps, fps_txt),
                         (self.mando, mando)):
            if obj.getText() != txt:
                obj.setText(txt)
