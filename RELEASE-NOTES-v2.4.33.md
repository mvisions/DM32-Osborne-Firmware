# Osborne 2.4.33

- Basada en el firmware 2.4.32; conserva el diseño gráfico, el CPS, el manual y los idiomas de esa versión.
- TETRA Voice está disponible tanto en VFO como en canales.
- En la ficha del canal TETRA, el modo TMO/DMO sigue siendo el ajuste guardado del canal.
- En el VFO TETRA, `*` mantenido alterna TMO/DMO. La asignación está limitada al VFO y se migra para los mapas de teclas guardados.
- El firmware conserva las tablas TETRA ACELP restauradas en 2.4.32 para que se mantenga la reproducción de voz.
- El CPS obtiene automáticamente la última release de firmware; cada nueva release debe incluir `osbornedmr.bin`, `updater.bin`, `dumper.bin` y `VERSION.txt`.
- Guías de Ajedrez Online DMR en español, inglés, ruso y chino: `docs/chess-online.*.md`. Desde Radio FM, `SK2 + 0` abre el menú oculto y la emisora sigue sonando durante la partida.

El código fuente contiene el receptor y el decodificador TETRA, pero no distribuye los datos de codebook ACELP de terceros. El binario de la release conserva el bloque ya restaurado de la 2.4.32.
