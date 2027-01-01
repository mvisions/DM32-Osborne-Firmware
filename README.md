# DM32 Osborne Firmware 2.6.47

Código fuente del firmware Osborne para Baofeng DM-32/DM-32UV (HR_C7000 / CK803S). Este repositorio contiene el firmware; el CPS web y sus paquetes de idioma están en [Osborne-CPS](https://github.com/mvisions/Osborne-CPS).

## DMR Tier III · recepción experimental

En Osborne CPS 3.6.48, configura un canal DMR desde **DMR Tier III** con los parámetros del canal de control (TSCC). Solo se admiten planes lineales y voz de grupo sin cifrar. En la radio, selecciona la memoria sin escanear: `T3 CC` indica el canal de control y `T3 RX` la portadora de tráfico. No es roaming ni ofrece registro o transmisión en la red. No se activa en las memorias DMR convencionales.

## TETRA

- TETRA Voice está disponible en VFO y canales.
- Cada canal guarda TMO/DMO en su ficha.
- En el VFO TETRA, `*` mantenido abre el selector visible **None / DMO / TMO**. DMO/TMO actualiza el modo guardado del VFO; en canales aplica un override temporal. Al sintonizar FM, el override vuelve a None.
- La elección manual de TETRA Voice se conserva al cambiar de zona o canal durante la sesión. La pantalla muestra el código de red TETRA **NAC/ECC** junto con MCC/MNC y CC cuando se decodifica.
- La recepción TETRA DMO tiene una ruta raw para FD6818B set-up B, probada en una radio física; TMO en set-up B aún no está validado.
- El código fuente incluye el receptor, el decodificador ACELP y las tablas TETRA Voice con su atribución.

## NOAA y ACARS

- **Menú → Utilidades → NOAA** agrupa **Satellite** y **Weather Radio**. **ACARS** sigue en **Utilidades**.
- Weather Radio recibe los siete canales NOAA, decodifica y guarda alertas SAME; permite escuchar continuamente o silenciar hasta detectar una alerta.
- En **NOAA → Weather Radio → Zona**, usa izquierda/derecha o el mando para alternar entre NOAA y las zonas regionales que tengan canales válidos. `WX-EU` Europa, `WX-AS` Asia, `WX-AF` África, `WX-NA` Norteamérica, `WX-SA` Sudamérica, `WX-OC` Oceanía, `WX-AN` Antártida. Se recuerdan la zona y el canal al salir. Sin una zona válida se vuelve a NOAA.
- **Utilidades → NOAA → Satellite → continente → satélite** muestra los pases de los satélites meteorológicos configurados desde **NOAA → Satélites** en el CPS regional. Elige `EU` para Europa. Los nombres `NOAA20` y `NOAA21` más el sufijo de dos letras identifican las entradas sin alterar el formato de la memoria de 25 satélites. Un continente sin entradas muestra la lista vacía. Se necesitan hora y posición. El seguimiento muestra trayectoria y horarios, sin sintonizar ni decodificar imágenes. Las alertas SAME terrestres se consultan en **NOAA → Weather Radio**.
- En el CPS regional, abre **NOAA → Radio del tiempo**, añade memorias AM/FM a la región, elige el canal inicial y pulsa **Usar como región inicial**. Edita el orden en **Zonas**. Se usan hasta siete canales por región, siempre en recepción y sin silenciar a la espera de SAME. Los canales FM con perfil APRS usan el receptor APRS normal. No se generan pronósticos ni se reciben imágenes de satélite.
- **Utilidades → ACARS → Mensajes** abre el receptor AM de solo escucha con el perfil de inicio de Osborne CPS 3.6.46. Si no hay perfil, se conserva el funcionamiento automático: último mensaje o 131.550 MHz. La selección de un continente en ACARS usa su lista y, si coincide con el perfil guardado, su frecuencia. Izquierda/derecha y el mando recorren la lista; las teclas numéricas permiten sintonizar temporalmente otra frecuencia. Los mensajes se conservan al cambiar de región.
- Bloque de configuración ACARS `0x44540012`, cuatro bytes: frecuencia en unidades de 10 Hz en los tres primeros bytes (little endian), región en el cuarto (`0` todas, `1` EU, `2` AS, `3` AF, `4` NA, `5` SA, `6` OC, `7` AN). Cuatro ceros seleccionan automático. El perfil admite 118.00000–136.99750 MHz. Un bloque ausente, de otra longitud o fuera de rango no se usa. Es independiente de NOAA.

## Ajedrez Online DMR

Puedes jugar por SMS DMR entre dos radios. Mantén **SK2 + 0** desde la radio FM, un canal o el VFO para abrir el menú oculto. La emisora FM o el canal/VFO sigue activo mientras navegas por el menú y abres una utilidad. Selecciona **2 Players / Online** para invitar al otro DMR ID.

Guías: [Español](docs/chess-online.es.md) · [English](docs/chess-online.en.md) · [Русский](docs/chess-online.ru.md) · [中文](docs/chess-online.zh.md).

## Compilar

Se necesita MSYS2 con `make` y el toolchain C-SKY GCC para CK803S. En PowerShell, añade al `PATH` las carpetas `bin` de MSYS2 y C-SKY, y ejecuta:

```powershell
cd src
make CROSS=csky-elfabiv2- OPTIMIZE=-Os GITVERSION=2.6.47 BUILD=build-osborne-2.6.47
```

La compilación usa `-Os` para ajustarse al límite de memoria flash CK803S; el enlazador falla si la imagen supera el área de aplicación. El resultado base es `src/build-osborne-2.6.47/osborne.bin`. Para generar la imagen con voz TETRA, ejecuta `make tetra-image`; consulta [docs/tetra.md](docs/tetra.md).

## Release

La versión 2.6.47 añade recepción experimental DMR Tier III y conserva los perfiles ACARS y NOAA. Consulta [las notas de versión](RELEASE-NOTES-v2.6.47.md) y [VERSION.txt](VERSION.txt).

Para que el CPS instale automáticamente nuevas versiones, cada Release de firmware debe publicar `osbornedmr.bin`, `updater.bin`, `dumper.bin` y `VERSION.txt` con esos nombres exactos. El CPS sincroniza la release estable más reciente cada hora.

## Actualización automática del CPS

El CPS web sincroniza la release estable más reciente de este repositorio cada hora. Para instalar automáticamente versiones nuevas, publica estos cuatro assets con esos nombres exactos en cada Release: `osbornedmr.bin`, `updater.bin`, `dumper.bin` y `VERSION.txt`. La primera línea de `VERSION.txt` debe ser `Osborne X.Y.Z` y coincidir con el tag.

## Donaciones

Si Osborne te resulta útil, puedes ayudar a mantener y ampliar el proyecto con una donación por [PayPal](https://paypal.me/recmega/10).

Se conservan los avisos y licencias de cada componente en [LICENSE](LICENSE) y [NOTICE](NOTICE).
