# Simulador Robofut 2026

Simulador 3D en Python con Panda3D, física Bullet y pyserial. Habla con la PCB de control en el entorno robot_sim según docs/sim_protocol.md.

## Instalación en Windows

```
cd sim
py -m pip install -r requirements.txt
```

## Uso

Lo más simple es correr el archivo sin argumentos, o darle doble clic.

```
py simulador.py
```

Se abre una ventana de inicio para elegir el modo, PCB por USB, PCB falsa o teclado, el puerto de una lista, los baudios, la vista inicial, partido o modo libre y las opciones. Con PCB falsa la arranca sola en otra consola y la cierra al salir.

También se puede llamar con argumentos y entonces no aparece la ventana.

PCB real por USB, con el firmware en robot_sim.

```
py simulador.py --puerto COM5
```

Sin hardware, con la PCB falsa. En una terminal

```
py pcb_falsa.py
```

y en otra

```
py simulador.py --puerto socket://localhost:7777
```

Solo teclado, sin serial.

```
py simulador.py --teclado
```

Opciones. `--baud` cambia los 115200 por defecto, `--vista planta` arranca con la vista desde arriba, `--libre` abre el modo libre, `--sin-ia` deja quieto al rival, `--ver-logs` imprime en consola las líneas # del robot, `--config` usa otro archivo de parámetros.

Teclas. E muestra u oculta las estadísticas y los logs del robot, ocultas al arrancar. El contador de fps está siempre arriba a la derecha. V alterna la vista 3D orbital y la planta ortogonal desde arriba, que deja la cancha vertical con la portería propia abajo y gira en el medio tiempo, arrastrar con el botón izquierdo gira la orbital, la rueda acerca o aleja, P pausa, R saque al centro, N partido nuevo, Esc sale. En modo teclado hay un mando virtual con los mismos botones que el real. Flechas o WASD son el joystick, J es UP y K es DOWN. UP da el golpe, DOWN al soltar cambia el nivel de velocidad, y UP con DOWN juntos 1 s entran o salen del menú. En el menú el robot queda quieto, el joystick arriba y abajo mueve el cursor y a los lados ajusta, UP corto pasa a la siguiente opción y DOWN corto la cambia o la ejecuta. Las opciones son t_kick, nivel, asistencia, control relativo o de cancha y calibrar IMU. La mezcla, la rampa, los niveles y el control de cancha copian el firmware del robot, con sus constantes en la sección teclado de config.yaml. Un panel a la izquierda muestra el menú o el estado del mando.

## Modo libre

Para aprender a manejar y practicar tiros. No hay rival ni reloj, solo la portería de enfrente. La barrera de la cancha no está, la pared va en el borde del mapa, de libre_largo por libre_ancho en config.yaml, 4 por 2.5 m por defecto. Las dos vistas muestran el mapa completo. Cuenta los goles y tras cada gol el balón vuelve al centro con el robot donde quedó. R reinicia posiciones y N pone los goles en cero.

## Archivos

- simulador.py, ventana, bucle y HUD.
- lanzador.py, ventana de inicio con tkinter.
- fisica.py, cancha, balón, robot y yugo.
- imu_sim.py, IMU simulada y línea I.
- mando_virtual.py, botones, menú y lógica del robot en modo teclado.
- enlace.py, serial con la PCB.
- ia.py, rival.
- partido.py, marcador, tiempos y tiempo muerto.
- graficos.py, geometría, cámara y textos.
- pcb_falsa.py, imita a la PCB por TCP.
- config.yaml, todos los parámetros físicos.

## Modelo

La física corre a paso fijo, 500 Hz por defecto, separada del render.

Robot. Caja de 20 cm que se mueve en el plano. Cada rueda tiene un motor DC lineal visto en la rueda, con par de arranque, velocidad libre, inercia reflejada y fricción seca. La tensión es mv/1000 por vbat. La llanta empuja con una fuerza proporcional al deslizamiento, limitada por mu por la carga normal en un círculo de fricción, así que patina si se le pide demasiado. La rueda loca solo aporta rodadura.

Balón. Esfera de Bullet con restitución, fricción, rodadura y arrastre del aire.

Yugo. La manivela acelera con una constante de tiempo mientras dura t_kick y frena al final. La placa sale carrera/2 por (1 menos cos theta). Si el balón está frente a la placa, no la atraviesa y recibe su velocidad con la restitución de la placa. Un golpe nuevo se ignora mientras dura otro, y t_kick se limita a 1500 ms.

IMU. Integra el yaw con el gz medido, con sesgo y ruido configurables. Al arrancar y con cada evento C pone el yaw en cero, manda calibrando por t_calib y luego calibrada. ax y ay van en el marco del robot, en mg, con un pasa bajas.

Enlace. Las líneas I salen a 100 Hz en un hilo aparte. Si no llega una línea S válida en timeout_s, el robot virtual se detiene. Si el puerto se cae, reintenta cada segundo.

Partido. Dos tiempos de 2 minutos con cambio de cancha. Gol cuando el balón cruza completo la línea. Tiempo muerto si el balón no sale de un círculo de r_muerto en t_muerto, con saque al centro. Sin sanciones.

## Ajuste

Todos los valores de config.yaml son genéricos. Al tener el robot real conviene medir primero la masa, el radio de llanta, la trocha, la velocidad máxima y el tiempo para llegar a ella, y ajustar motor y llanta hasta que coincidan.
