# OpenDMR MIURA X 22.03

## Español

Corrección de las partidas de ajedrez y mejora del modo contra RADIO.

- **Reglas:** las jugadas que dejan al rey en jaque se rechazan; el jaque, el jaque mate y las tablas por ahogado se detectan en modo de un jugador y en dos jugadores.
- **Fin de partida:** al dar mate se bloquean nuevas jugadas y se muestra el resultado.
- **Celebración:** el ganador ve una animación y oye una melodía breve; el jugador que pierde ve una animación distinta de derrota.
- **Rival RADIO:** espera aproximadamente 3 segundos antes de responder, mientras la interfaz sigue activa.
- **Colores:** se mantienen las piezas blancas para el jugador local y negras para `RADIO`.
- **TETRA:** no está implementado.

Antes de instalar, respalda las dos memorias SPI y el codeplug.

## English

Chess game-logic correction and an improved game against RADIO.

- **Rules:** moves that leave the king in check are rejected; check, checkmate, and stalemate are detected in both one-player and two-player games.
- **Game end:** checkmate ends the game and blocks further moves.
- **Celebration:** the winner sees an animation and hears a short melody; the losing player sees a distinct defeat animation.
- **RADIO opponent:** waits about 3 seconds before responding while the interface remains responsive.
- **Colours:** the local player remains white and `RADIO` remains black.
- **TETRA:** not implemented.

Back up both SPI flashes and the codeplug before installing.
