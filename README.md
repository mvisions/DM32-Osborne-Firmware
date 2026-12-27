# DM32 Osborne Firmware 2.4.33

Código fuente del firmware Osborne para Baofeng DM-32/DM-32UV (HR_C7000 / CK803S). Este repositorio contiene el firmware; el CPS web y sus paquetes de idioma están en [Osborne-CPS](https://github.com/mvisions/Osborne-CPS).

## TETRA

- TETRA Voice está disponible en VFO y canales.
- Cada canal guarda TMO/DMO en su ficha.
- En VFO TETRA, `*` mantenido alterna TMO/DMO; esa asignación no afecta al modo canal.
- El código incluye el receptor y el decodificador ACELP. Los datos de codebook de terceros no se distribuyen en el código fuente; el firmware oficial 2.4.33 conserva el bloque de voz restaurado en 2.4.32.

## Compilar

Se necesita MSYS2 con `make` y el toolchain C-SKY GCC para CK803S. En PowerShell, añade al `PATH` las carpetas `bin` de MSYS2 y C-SKY, y ejecuta:

```powershell
cd src
make CROSS=csky-elfabiv2- GITVERSION=2.4.33 BUILD=build-osborne-2.4.33
```

El resultado es `src/build-osborne-2.4.33/osborne.bin`. La compilación de fuente deja vacío el espacio de codebook TETRA; para una imagen propia, consulta [docs/tetra.md](docs/tetra.md) y usa únicamente datos que tengas permiso para utilizar.

## Release

La versión 2.4.33 conserva los cambios gráficos, CPS, manual e idiomas de 2.4.32, y añade el interruptor TMO/DMO de VFO. Consulta [RELEASE-NOTES-v2.4.33.md](RELEASE-NOTES-v2.4.33.md) y [VERSION.txt](VERSION.txt).

Se conservan los avisos y licencias de cada componente en [LICENSE](LICENSE) y [NOTICE](NOTICE).
