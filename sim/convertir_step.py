"""Convierte el STEP del robot a una malla que carga el simulador, modelo_robot.npz.

Solo hace falta correrlo cuando cambie el STEP. Necesita cadquery, que no es parte del
simulador, py -m pip install cadquery.

  py convertir_step.py                        usa "Robofut galileo 2.0.step"
  py convertir_step.py otro.step salida.npz

El STEP está en mm, X hacia adelante, Z hacia arriba y Z=0 en el piso. Se pasa a metros y se
centra en X para que el centro del robot quede en el origen. Los sólidos van en el orden del
STEP, carrocería, electrónica y paleta del yugo.
"""
import os
import sys

import numpy as np
import cadquery as cq

AQUI = os.path.dirname(os.path.abspath(__file__))
NOMBRES = ('carroceria', 'electronica', 'paleta')


def main():
    ruta = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, 'Robofut galileo 2.0.step')
    salida = sys.argv[2] if len(sys.argv) > 2 else os.path.join(AQUI, 'modelo_robot.npz')
    solidos = cq.importers.importStep(ruta).solids().vals()
    if len(solidos) != len(NOMBRES):
        sys.exit('Se esperaban %d solidos y hay %d' % (len(NOMBRES), len(solidos)))
    bb = cq.Compound.makeCompound(solidos).BoundingBox()
    cx = bb.center.x
    datos = {}
    for nombre, s in zip(NOMBRES, solidos):
        v, f = s.tessellate(0.3, 0.2)
        v = np.array([(p.x - cx, p.y, p.z) for p in v], dtype=np.float32) / 1000.0
        datos[nombre + '_v'] = v
        datos[nombre + '_f'] = np.array(f, dtype=np.int32)
        print(nombre, len(v), 'vertices', len(f), 'triangulos')
    np.savez_compressed(salida, **datos)
    print('largo %.1f mm  ancho %.1f mm  alto %.1f mm' % (bb.xlen, bb.ylen, bb.zlen))
    print('escrito', salida)


if __name__ == '__main__':
    main()
