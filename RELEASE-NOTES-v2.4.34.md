# Osborne 2.4.34

- Añade **SOS Morse** a Utilidades: la opción del menú pide confirmación; **SK2+1** lo inicia directamente en VFO o canales FM.
- Durante el SOS, el equipo emite una sola secuencia Morse por el canal activo y reproduce el tono por el altavoz. La pantalla invierte blanco/negro siguiendo los puntos y rayas y muestra la frecuencia TX.
- Añade **Ir a casa**: enciende GPS al abrir la función si estaba apagado; permite memorizar hasta ocho puntos con nombre, editarlos desde CPS y navegar con flecha GPS relativa al rumbo de marcha.
- La navegación muestra distancia horizontal y un medidor de proximidad persona-casa: 100 % al llegar, 90 % a 20 m, 80 % a 100 m y menos cuadros a mayor distancia.
- Utilidades reúne SOS, linterna, Ajedrez e Ir a casa. Se mantienen TETRA Voice en VFO y canales, TMO/DMO en la ficha del canal y el cambio de VFO con `*` mantenido.
- El binario y las fuentes incluyen las tablas TETRA ACELP con atribución; la herramienta de empaquetado las integra en la imagen de voz.
- Los nuevos textos del firmware están traducidos en inglés, español, ruso y chino.

La flecha de navegación usa el rumbo de desplazamiento del GPS: el equipo no tiene magnetómetro, por lo que hay que caminar para que la orientación sea fiable. SOS solo transmite en FM analógica y mantiene las comprobaciones normales de transmisión. No se ha realizado una prueba RF/voz en radio física para esta compilación.
