# Protocolo serial del modo simulación

Enlace USB serial entre la PCB de control (ESP32-S3) y la PC. Texto ASCII, una línea por mensaje, terminada en salto de línea. Los campos van separados por comas. Las líneas que empiezan con # son logs y se ignoran.
Convención de ejes. Z hacia arriba, yaw positivo antihorario visto desde arriba.

## Robot a PC, 50 Hz
S,seq,mv_l,mv_r,flags,level
- mv_l y mv_r van de -1000 a 1000 y son las órdenes finales de cada llanta, ya con mezcla, rampa, asistencia de rumbo y límites.
- seq es un contador de 0 a 255.
- flags es una máscara. bit0 asistencia activa, bit1 enlace con el mando OK, bit2 failsafe activo.
- level es el nivel de velocidad máxima del mando.

K,kick_ms
Evento único al iniciar un golpe del yugo, con la duración del golpe en ms.

C
Evento. El robot pide calibrar la IMU.

## PC a robot, 100 Hz
I,flags,gz,yaw,ax,ay
- Misma información que la trama real de la IMU.
- flags bit0 calibrada, bit1 calibrando.
- gz en unidades de 0.1 grados por segundo.
- yaw en 0.01 grados, de -18000 a 18000.
- ax y ay en mg.
- Tras recibir C, la PC pone el yaw en cero, manda calibrando por 2 s y luego calibrada.

## Trama binaria real de la IMU (L432KC a S3 por UART)
12 bytes, little endian. 0xAA, 0x55, flags (u8), gz (i16), yaw (i16), ax (i16), ay (i16), crc8 (u8).
Mismos campos, flags y unidades que la línea I. El robot convierte las dos fuentes a la misma estructura interna, así que solo cambia el parser.
Comando de la S3 a la IMU por el mismo UART, un byte 0x43 (letra C) para calibrar.

## Reglas
- En robot_sim no se imprimen logs sin el prefijo #.
- Cualquier cambio de este protocolo se hace aquí primero y luego en el firmware y el simulador.
