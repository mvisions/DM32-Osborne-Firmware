# Ajedrez por SMS

El servicio de ajedrez usa el transporte SMS privado del canal digital. No usa Meshtastic ni crea una frecuencia nueva.

## Seguridad de la partida

La partida se identifica con un número aleatorio/secuencial y el DMR ID de cada radio. El nombre transmitido no se usa para autorizar movimientos. Al recibir un `MOVE`, se comprueba:

1. que existe una partida activa;
2. que el emisor es el rival aceptado;
3. que coincide el identificador de partida;
4. que el número de jugada es el siguiente;
5. que el turno y la geometría básica de la pieza son válidos.

Los comandos `CHESS` se consumen antes de guardarse en la bandeja SMS normal, de modo que varias partidas pueden coexistir en la misma frecuencia sin mezclarse.
