# OpenDMR MIURA IX 21.0 — development pre-release

## Español

Trabajo inicial para la versión 21.0 de DM-32/DM-32UV:

- **NXDN Type‑1 RX:** se separa el bit-order de recepción (salida S0, desplazamiento a la derecha) del generador TX y se alinea cada slot de 49 bits con la estructura SACCH, incluidos FACCH/datos. Falta validar con una captura de otra radio; el TX no se ha modificado.
- **Ajedrez:** al rechazar un movimiento del alfil, la interfaz indica que la diagonal debe estar libre; al pulsar sobre otra pieza propia, la selección cambia a esa pieza. En modo de un jugador se limita la búsqueda de respuestas de captura para evitar bloquear la interfaz al abrirse líneas largas. La geometría del movimiento se mantiene y falta comprobar el caso en la radio.
- **TETRA:** v21 no incluye un modo TETRA; la siguiente fase de integración se reserva para v22. El DM-32 necesita una ruta de muestreo más rápida y una decisión sobre las bibliotecas GPL-3.
- **CPS e idiomas:** se revisaron las fuentes del CPS Alpha 16.0 y el ZIP de idiomas 16.0. No necesitan cambios para la corrección RX actual; ambos ya contemplan NXDN Type‑1/AES. El CPS y los idiomas necesitarán etiquetas/campos nuevos si se añade un modo TETRA.

Antes de actualizar, haz una copia de seguridad completa de las dos memorias SPI y del codeplug; la memoria de datos contiene la calibración individual de la radio. Sigue la guía de instalación incluida en el paquete. Para obtener el código fuente completo, descarga el ZIP personalizado `OpenDMR-21.0-MIURA-IX-pre1-source.zip` de los activos de esta release; los enlaces automáticos "Source code" de GitHub no sustituyen ese paquete.

### Instalación rápida

1. Descarga el ZIP que corresponda al modelo exacto: `DM32` o `DM-32UV`.
2. Con la radio apagada y el cable conectado, respalda **program** y **data** dos veces con `tools/backup/dm32_dump.py`; verifica que cada pareja de lecturas sea idéntica y guarda también una copia del codeplug.
3. Para escribir el firmware normal, ejecuta `py -u tools\backup\dm32_dump.py COM6 program opendmr.bin --write --start 0xC000`, cambia `COM6` por tu puerto y enciende la radio dentro de 30 segundos, sin pulsar teclas. El bootloader queda intacto.
4. Después del reinicio, abre `opendmr-cps-alpha.html` en Chrome/Edge y escribe el codeplug. Reserva `opendmr_BFUV32.bin` para el procedimiento especial de actualización stock descrito en la guía completa.

## English

Initial work for OpenDMR 21.0 on DM-32/DM-32UV:

- **NXDN Type‑1 RX:** receive bit order (S0 output, right shift) is separated from the TX generator and each 49-bit slot is aligned from SACCH structure, including FACCH/data positions. Validation against a capture from another radio is still pending; TX is unchanged.
- **Chess:** rejected bishop moves now explain that the diagonal must be clear; selecting another friendly piece reselects it. Single-player capture-reply search is bounded to keep the UI responsive when lines open. Move geometry is unchanged and the reported case still needs radio confirmation.
- **TETRA:** v21 contains no TETRA mode; the next integration phase is reserved for v22. DM-32 needs a higher-rate sample path and a decision on the GPL-3 libraries.
- **CPS and languages:** reviewed the CPS Alpha 16.0 source and the 16.0 language ZIP. No changes are needed for the current RX fix; both already cover NXDN Type‑1/AES. New TETRA labels and channel fields would be required if a TETRA mode is added.

Before updating, make a complete backup of both SPI flashes and the codeplug; the data flash contains radio-specific calibration. Follow the installation guide in the package. For the complete source, download the custom `OpenDMR-21.0-MIURA-IX-pre1-source.zip` release asset; GitHub's automatically generated "Source code" archives are not a substitute for that package.

### Quick installation

1. Download the ZIP for the exact radio model: `DM32` or `DM-32UV`.
2. With the radio off and the cable connected, back up **program** and **data** twice using `tools/backup/dm32_dump.py`; confirm each pair of reads is identical and save a codeplug backup too.
3. To write the normal firmware, run `py -u tools\backup\dm32_dump.py COM6 program opendmr.bin --write --start 0xC000`, replacing `COM6` with your port. Turn the radio on within 30 seconds without pressing a key. The bootloader is not overwritten.
4. After reboot, open `opendmr-cps-alpha.html` in Chrome/Edge and write the codeplug. Use `opendmr_BFUV32.bin` only for the special stock-loader procedure in the full guide.

## Русский

Предварительная версия OpenDMR MIURA IX 21.0 для Baofeng DM-32UV и DM32.

- **NXDN Type‑1 RX:** приём использует правильный порядок битов LFSR и выравнивает 49-битовые голосовые позиции по структуре SACCH. Передачу не меняли; совместимость необходимо проверить по записи с другой радиостанции.
- **Шахматы:** ограничен поиск ответных взятий компьютера, чтобы длинные диагонали не задерживали интерфейс. При недопустимом ходе слоном появится подсказка о свободной диагонали; проверка геометрии хода не менялась.
- **TETRA:** в версии 21.0 декодера нет. Для DM32 требуется более быстрый тракт выборок; следующий этап интеграции планируется для версии 22.0.
- **CPS и языки:** проверены исходники CPS Alpha 16.0 и языковой пакет 16.0; для текущих исправлений изменения не нужны.

Перед обновлением полностью сохраните обе SPI Flash и codeplug: во Flash данных есть индивидуальная калибровка радиостанции. Следуйте руководству по установке в архиве. Полный исходный код находится в приложенном ZIP `OpenDMR-21.0-MIURA-IX-pre1-source.zip`; автоматически созданные GitHub архивы «Source code» не заменяют его.

### Краткая установка

1. Скачайте ZIP для точной модели: `DM32` или `DM-32UV`.
2. Выключите радиостанцию, подключите кабель и дважды сохраните разделы **program** и **data** с помощью `tools/backup/dm32_dump.py`. Убедитесь, что пары копий совпадают; отдельно сохраните codeplug.
3. Для обычной прошивки выполните `py -u tools\backup\dm32_dump.py COM6 program opendmr.bin --write --start 0xC000`, заменив `COM6` на свой порт. Включите радио в течение 30 секунд, не нажимая клавиши. Загрузчик не перезаписывается.
4. После перезапуска откройте `opendmr-cps-alpha.html` в Chrome/Edge и запишите codeplug. `opendmr_BFUV32.bin` используйте только для специальной процедуры stock-загрузчика из полной инструкции.

## 中文

OpenDMR MIURA IX 21.0 预发布版本，适用于 Baofeng DM-32UV 和 DM32。

- **NXDN Type‑1 接收：**修正接收 LFSR 位序，并按 SACCH 结构对齐 49 位语音位置；发射端未更改，仍需用另一台电台的录音验证互通。
- **象棋：**限制单人模式的应答吃子搜索，避免长对角线让界面长时间无响应。象走法被拒绝时会提示对角线必须畅通；走法几何规则本身未更改。
- **TETRA：**21.0 尚无 TETRA 解码器。DM32 需要更高速的采样通路；下一阶段计划在 22.0 继续集成。
- **CPS 与语言包：**已核对 CPS Alpha 16.0 源码和 16.0 语言包；当前修复无需修改它们。

升级前请完整备份两颗 SPI Flash 和 codeplug；数据 Flash 含本机专属校准信息。请遵循压缩包内的安装指南。完整源码请下载本 release 资产中的自定义文件 `OpenDMR-21.0-MIURA-IX-pre1-source.zip`；GitHub 自动生成的「Source code」压缩包不能代替该文件。

### 快速安装

1. 下载与电台准确型号对应的 ZIP：`DM32` 或 `DM-32UV`。
2. 关闭电台并连接写频线，用 `tools/backup/dm32_dump.py` 将 **program** 和 **data** 各备份两次；确认每组两份完全一致，并另存 codeplug。
3. 写入普通固件时运行 `py -u tools\backup\dm32_dump.py COM6 program opendmr.bin --write --start 0xC000`，将 `COM6` 换成实际端口。30 秒内开机且不要按键；此操作不会覆盖 bootloader。
4. 电台重启后，用 Chrome/Edge 打开 `opendmr-cps-alpha.html` 并写入 codeplug。`opendmr_BFUV32.bin` 仅用于完整指南中的 stock bootloader 特殊流程。
