# Osborne Firmware 2.6.47 · DM-32 / DM-32UV

- **DMR Tier III experimental y solo recepción**: seguimiento de asignaciones de voz de grupo sin cifrar desde un canal de control configurado. La radio vuelve al control al finalizar la llamada o perder la señal.
- Requiere [Osborne CPS 3.6.48](https://mvisions.github.io/Osborne-CPS/) para configurar TSCC, LPCN, separación, código de color, ranura y lista de grupos opcional. Solo planes lineales de 6,25, 12,5 o 25 kHz.
- Selecciona la memoria sin escanear. `T3 CC` identifica el control y `T3 RX` el tráfico. No admite registro, transmisión ni descubrimiento automático del plan. No actives Tier III en repetidores DMR convencionales.
- Se conservan ACARS, NOAA y voz TETRA. Guarda una copia de la radio antes de actualizar. Las pruebas de software no sustituyen la validación de cobertura y audio con una red real.
