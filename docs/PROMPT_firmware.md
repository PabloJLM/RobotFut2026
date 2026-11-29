# Prompt para Claude Code, firmware

Abrir Claude Code en la raíz de robofut2026 y pegar esto.

```
Lee CLAUDE.md, los PDF de docs y docs/sim_protocol.md. Trabaja solo en mando, robot e imu. Empieza por el mando y el robot, en ese orden. La IMU física queda para después.
Parte del código de prueba que ya funciona en mando.
En el robot crea dos entornos de PlatformIO, robot y robot_sim. En robot_sim, definido con -DSIM_MODE, los pines de BTS7960 y TB6612 no se manejan y quedan en bajo. La IMU no se lee del UART sino de las líneas I por el USB serial, y el robot manda las líneas S, K y C según docs/sim_protocol.md. En este entorno no se imprimen logs sin el prefijo #.
Todo lo demás usa el mismo código en los dos entornos. Enlace ESP-NOW, failsafe, mezcla, rampa, asistencia de rumbo, golpe del yugo y comandos del menú deben vivir en módulos comunes, y solo la capa de salida cambia entre robot y robot_sim.
Los GPIO de los drivers y del LED todavía no están confirmados, déjalos como constantes marcadas con TODO. El robot imprime su MAC al arrancar para que yo la ponga en el mando.
Antes de escribir, dime tus dudas y supuestos. Al terminar dime cómo probar el enlace por serial.
```
