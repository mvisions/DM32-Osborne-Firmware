# DM32 Osborne Firmware 2.4.34

Código fuente del firmware Osborne para Baofeng DM-32/DM-32UV (HR_C7000 / CK803S). Este repositorio contiene el firmware; el CPS web y sus paquetes de idioma están en [Osborne-CPS](https://github.com/mvisions/Osborne-CPS).

## TETRA

- TETRA Voice está disponible en VFO y canales.
- Cada canal guarda TMO/DMO en su ficha.
- En VFO TETRA, `*` mantenido alterna TMO/DMO; esa asignación no afecta al modo canal.
- El código fuente incluye el receptor, el decodificador ACELP y las tablas TETRA Voice con su atribución.

## Ajedrez Online DMR

Puedes jugar por SMS DMR entre dos radios. Para entrar desde la radio FM, sintoniza tu emisora favorita y mantén **SK2 + 0** para abrir el menú oculto; la emisora sigue sonando mientras abres **Menú → Ajedrez** y juegas. Selecciona **2 Players / Online** para invitar al otro DMR ID.

Guías: [Español](docs/chess-online.es.md) · [English](docs/chess-online.en.md) · [Русский](docs/chess-online.ru.md) · [中文](docs/chess-online.zh.md).

## Compilar

Se necesita MSYS2 con `make` y el toolchain C-SKY GCC para CK803S. En PowerShell, añade al `PATH` las carpetas `bin` de MSYS2 y C-SKY, y ejecuta:

```powershell
cd src
make CROSS=csky-elfabiv2- GITVERSION=2.4.34 BUILD=build-osborne-2.4.34
```

La compilación usa optimización de tamaño para el límite de memoria flash CK803S; el enlazador falla si la imagen supera el área de aplicación. El resultado base es `src/build-osborne-2.4.34/osborne.bin`. Para generar la imagen con voz TETRA, ejecuta `make CROSS=csky-elfabiv2- GITVERSION=2.4.34 BUILD=build-osborne-2.4.34 build-osborne-2.4.34/osborne_tetra.bin`; consulta [docs/tetra.md](docs/tetra.md).

## Release

La versión 2.4.34 añade SOS Morse con aviso visual y **Ir a casa**, que guarda destinos GPS con nombre y muestra flecha de rumbo y proximidad. CPS 2.4.34 puede leer, editar y escribir estos destinos. La fuente incluye las tablas TETRA ACELP redistribuidas con autorización y atribución. Consulta [RELEASE-NOTES-v2.4.34.md](RELEASE-NOTES-v2.4.34.md) y [VERSION.txt](VERSION.txt).

Para que el CPS instale automáticamente nuevas versiones, cada Release de firmware debe publicar `osbornedmr.bin`, `updater.bin`, `dumper.bin` y `VERSION.txt` con esos nombres exactos. El CPS sincroniza la release estable más reciente cada hora.

## Actualización automática del CPS

El CPS web sincroniza la release estable más reciente de este repositorio cada hora. Para instalar automáticamente versiones nuevas, publica estos cuatro assets con esos nombres exactos en cada Release: `osbornedmr.bin`, `updater.bin`, `dumper.bin` y `VERSION.txt`. La primera línea de `VERSION.txt` debe ser `Osborne X.Y.Z` y coincidir con el tag.

Se conservan los avisos y licencias de cada componente en [LICENSE](LICENSE) y [NOTICE](NOTICE).
