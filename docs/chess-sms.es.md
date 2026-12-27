# Ajedrez por SMS — MIURA V

## Frecuencia y canal

El ajedrez utiliza el **canal que esté seleccionado en la radio**. No crea una frecuencia nueva ni utiliza Meshtastic. Las dos radios deben tener la misma frecuencia y configuración digital: modo DMR, color code, ranura y demás parámetros del canal.

El mensaje se envía como SMS privado al ID DMR del rival y utiliza el formato SMS DMR configurado en la radio: DMR, Hytera o Motorola.

## Cómo jugar

1. Selecciona el mismo canal DMR en las dos radios.
2. Abre **Menú → Ajedrez**.
3. Introduce el ID DMR del rival y pulsa **LEFT/OK** para enviar la invitación.
4. El rival recibe la invitación y pulsa **LEFT/OK** para aceptarla.
5. La radio que invita juega con blancas; la que acepta juega con negras.
6. Los movimientos se envían únicamente entre los dos ID DMR asociados a esa partida.

## Partidas en la misma frecuencia

Cada partida tiene un identificador propio. Los mensajes de otras partidas o de otros jugadores se ignoran, aunque estén en el mismo canal.

## Reiniciar una partida

En **Menú → Ajedrez**, pulsa **SK1** para eliminar la partida actual. Esto permite iniciar otra partida si se pierde la señal o si se desea cambiar de rival.

## Estado de la pre-release

Esta versión es experimental. Comprueba primero el funcionamiento entre dos radios cercanas antes de utilizarla a distancia.

## Cómo mover una pieza

Durante tu turno, usa **UP/DOWN/LEFT/RIGHT** para mover el cursor por el tablero. Pulsa **OK** para seleccionar la pieza, desplaza el cursor hasta la casilla de destino y pulsa **OK** otra vez. El firmware valida el movimiento y envía automáticamente el SMS `CHESS MOVE` al rival.
