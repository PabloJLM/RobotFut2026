# Prompt para Claude Code, simulador

Abrir otra sesión de Claude Code en la raíz de robofut2026 y pegar esto.

```
Lee CLAUDE.md y docs/sim_protocol.md. Trabaja solo en la carpeta sim, sin tocar mando, robot ni imu.
Haz un simulador 3D en Python con Panda3D y su física Bullet, con pyserial para hablar con la PCB de control según docs/sim_protocol.md. El puerto serial se pasa por argumento.
Escena. Cancha de 1.60 por 0.95 m con barrera alrededor y aberturas en las porterías, un balón de menos de 100 g y dos robots de 20 cm por lado. Cámara orbital y una vista cenital, con un HUD que muestre yaw, mv_l, mv_r, asistencia, enlace y marcador.
Fidelidad. Lo más realista que se pueda. Modelo de tracción diferencial con dinámica de motor y agarre de llantas, masa e inercia del robot, fricción de rodadura y restitución del balón. El golpe del yugo se modela como un impulso sobre el balón mientras dura el ciclo, según el t_kick que llega en el evento K. Todos los parámetros físicos van en un config.yaml con valores por defecto razonables, para ajustarlos después con el robot real.
El robot del jugador se mueve con las órdenes S. El simulador integra el yaw y manda las líneas I a 100 Hz. Responde al evento C como indica el protocolo.
El segundo robot es una IA simple, persigue el balón y lo empuja hacia la portería contraria, con el mismo modelo físico.
Incluye un modo teclado sin serial para desarrollar, y un script que simule la PCB y mande líneas S falsas para probar sin hardware.
Marcador y dos tiempos de 2 minutos. Sin sanciones por ahora.
Antes de escribir, dime tus dudas y supuestos.
```

## Supuestos pendientes de confirmar
- Barrera alrededor con aberturas en las porterías, sin faltas ni regla de gol desde fuera del área.
- Parámetros de llantas, masa y motor con valores típicos, ajustables en config.yaml.
- Python con Panda3D.
