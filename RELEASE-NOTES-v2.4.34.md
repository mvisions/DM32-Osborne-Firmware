# Osborne Firmware 2.4.34

## Español

- Añade SOS Morse en **Utilidades**; desde el menú solicita confirmación y **SK2 + 1** lo activa directamente. Emite una secuencia en el canal FM analógico activo y muestra el patrón con destellos en pantalla.
- Añade **Ir a casa**, con hasta ocho destinos GPS con nombre, navegación por rumbo de desplazamiento, distancia horizontal y medidor de proximidad.
- Conserva TETRA Voice en VFO y canales y los cambios TMO/DMO de 2.4.33.
- Corrige el bloqueo al abrir el submenú Utilidades en acciones que no muestran un valor.
- Las fuentes y el binario incluyen las tablas TETRA ACELP, con atribución y autorización de redistribución confirmada por el mantenedor. Los nuevos textos del firmware están en inglés, español, ruso y chino.
- La imagen se optimiza para caber en el área de aplicación del CK803S; el enlazador rechaza compilaciones que la exceden.
- Las rutas de RF y audio en tiempo real conservan `-O2`; la optimización de tamaño se limita a la interfaz y los servicios no críticos.
- El código fuente está disponible en este repositorio.

**Nota:** la transmisión SOS, la navegación GPS y la pantalla requieren validación en una radio física. SOS solo opera en FM analógica y mantiene las comprobaciones normales de transmisión.

## English

- Adds Morse SOS to **Utilities**. The menu asks for confirmation; **SK2 + 1** starts it immediately. It sends one sequence on the active analog FM channel and flashes the display in time with the pattern.
- Adds **Go Home**, with up to eight named GPS destinations, a course-over-ground navigation arrow, horizontal distance and a proximity meter.
- Retains TETRA Voice in VFO and channel modes and the TMO/DMO changes from 2.4.33.
- Fixes a hang when opening the Utilities submenu on action-only items with no displayed value.
- The source and firmware binary include the TETRA ACELP tables, with attribution and redistribution authorization confirmed by the maintainer. New firmware text is available in English, Spanish, Russian and Chinese.
- The image is size-optimized for the CK803S application area; the linker rejects builds that exceed it.
- Real-time RF and audio paths remain at `-O2`; size optimization is limited to the interface and non-critical services.
- The firmware source is available in this repository.

**Note:** SOS transmission, GPS navigation and display behavior still require validation on a physical radio. SOS operates only on analog FM and retains the normal transmit checks.

## Русский

- В меню **Утилиты** добавлен вызов SOS азбукой Морзе. При запуске из меню требуется подтверждение; сочетание **SK2 + 1** запускает его сразу. Радиостанция передаёт одну последовательность по активному аналоговому FM-каналу, а экран мигает в такт сигналу.
- Добавлена функция **Домой**: до восьми именованных GPS-точек, стрелка навигации по направлению движения, горизонтальное расстояние и индикатор приближения.
- Сохранена голосовая связь TETRA в режимах VFO и каналов, а также изменения TMO/DMO из версии 2.4.33.
- Исправлена блокировка при открытии подменю «Утилиты» для действий без отображаемого значения.
- Исходный код и бинарная прошивка содержат таблицы TETRA ACELP с указанием источника и подтверждённым сопровождающим проекта разрешением на распространение. Новые тексты прошивки доступны на английском, испанском, русском и китайском языках.
- Образ оптимизирован по размеру для области приложения CK803S; компоновщик отклоняет сборки, превышающие её.
- Пути радиотракта и звука реального времени сохраняют `-O2`; оптимизация размера применяется только к интерфейсу и некритичным службам.
- Исходный код прошивки опубликован в этом репозитории.

**Примечание:** передачу SOS, GPS-навигацию и отображение на экране необходимо проверить на физической радиостанции. SOS работает только в аналоговом FM-режиме и проходит обычные проверки передатчика.

## 简体中文

- 在**实用工具**中新增摩尔斯 SOS。通过菜单启动时会要求确认；按 **SK2 + 1** 可立即启动。设备会在当前模拟 FM 信道发送一组 SOS 信号，屏幕会随信号节奏闪烁。
- 新增**回家**功能：最多保存八个带名称的 GPS 目的地，并显示基于行进方向的导航箭头、水平距离和接近度指示器。
- 保留 VFO 和信道模式下的 TETRA 语音功能，以及 2.4.33 中的 TMO/DMO 更新。
- 修复了打开“实用工具”子菜单时，纯操作项导致界面卡住的问题。
- 源代码和固件二进制文件包含 TETRA ACELP 表，并注明来源；维护者已确认重新分发授权。新增固件文本提供英语、西班牙语、俄语和中文版本。
- 固件映像已进行尺寸优化以适配 CK803S 应用区；超出空间的构建会被链接器拒绝。
- 实时射频和音频路径保留 `-O2`；尺寸优化仅用于界面和非关键服务。
- 固件源代码已发布在此仓库中。

**注意：** SOS 发射、GPS 导航和屏幕显示仍需在实体电台上验证。SOS 仅在模拟 FM 下工作，并遵循正常的发射检查。
