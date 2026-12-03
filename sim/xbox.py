"""Control de Xbox como mando virtual. Panda3D lo lee sin librerías extra.

Copia el mando real, el joystick izquierdo o la cruceta son el joystick, A o RB son UP y B o LB son DOWN.
Mantener Start 1 s abre y cierra el menú, igual que UP y DOWN juntos.
"""
from panda3d.core import InputDevice, GamepadButton


class Xbox:
    def __init__(self, base, cfg):
        self.base = base
        self.zona = cfg['zona_muerta']
        self.signo_y = -1 if cfg['invertir_y'] else 1
        self.pad = None

    def conectado(self):
        if self.pad is not None and not self.pad.connected:
            self.pad = None
        if self.pad is None:
            pads = self.base.devices.getDevices(InputDevice.DeviceClass.gamepad)
            if pads:
                self.pad = pads[0]
        return self.pad is not None

    def _eje(self, eje):
        v = self.pad.findAxis(eje).value
        if abs(v) < self.zona:
            return 0.0
        # Reescala para que el recorrido útil empiece en cero tras la zona muerta
        v = (abs(v) - self.zona) / (1 - self.zona) * (1 if v > 0 else -1)
        return max(-1.0, min(1.0, v))

    def _boton(self, boton):
        return self.pad.findButton(boton).pressed

    def leer(self):
        """Devuelve (x, y, up, down) con x e y de -127 a 127. Sin control todo en cero."""
        if not self.conectado():
            return 0, 0, False, False
        x = self._eje(InputDevice.Axis.left_x)
        y = self._eje(InputDevice.Axis.left_y) * self.signo_y
        x += self._boton(GamepadButton.dpad_right()) - self._boton(GamepadButton.dpad_left())
        y += self._boton(GamepadButton.dpad_up()) - self._boton(GamepadButton.dpad_down())
        up = self._boton(GamepadButton.face_a()) or self._boton(GamepadButton.rshoulder())
        down = self._boton(GamepadButton.face_b()) or self._boton(GamepadButton.lshoulder())
        # Start cuenta como UP y DOWN juntos
        if self._boton(GamepadButton.start()):
            up = down = True
        x = int(max(-1.0, min(1.0, x)) * 127)
        y = int(max(-1.0, min(1.0, y)) * 127)
        return x, y, up, down
