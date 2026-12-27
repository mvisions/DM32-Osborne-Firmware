# OpenDMR 0.17.0 MIURA V — pre-release

## Ajedrez por SMS de radio

MIURA V añade una partida de ajedrez entre dos radios DMR usando SMS privados.

- Las invitaciones, aceptaciones, movimientos y cancelaciones llevan el prefijo `CHESS`.
- Cada partida tiene un identificador y se valida además el DMR ID del rival.
- Una radio descarta los movimientos de otras partidas o de otros participantes de la frecuencia.
- La partida empieza con blancas para quien invita y negras para quien acepta.
- El menú **Ajedrez** muestra el estado y permite eliminar/resetear una partida con SK1.
- Se admiten movimientos UCI cortos (`e2e4`, `e7e8q`); el firmware valida turno, pieza, destino y trayectoria.

## Protocolo

```text
CHESS INVITE <game> <name> W
CHESS ACCEPT <game> <name> B
CHESS MOVE <game> <ply> <uci>
CHESS CANCEL <game>
```

Los nombres son solo presentación; la autorización real se hace por `game` y DMR ID.

## Estado de esta pre-release

La fuente y la integración de firmware están preparadas para la fase de pruebas. La persistencia de la partida tras apagar la radio y la pantalla completa de entrada del rival/movimiento deben validarse antes de publicar binarios como versión estable.
