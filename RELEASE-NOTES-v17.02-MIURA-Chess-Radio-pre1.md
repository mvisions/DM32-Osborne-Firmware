# OpenDMR MIURA Chess Online with Radio 17.02 — pre-release

## Español

Esta versión añade dos modos en **Menú → Ajedrez**:

- **1 Player / Radio**: pulsa **RIGHT** para seleccionar el modo y **GREEN/OK** para comenzar. Tú juegas con blancas y la radio responde automáticamente con negras. Este modo es local: no necesita PC, SMS ni otra radio.
- **2 Players / Online**: pulsa **LEFT** para seleccionar el modo. Introduce el DMR ID del rival con el teclado y pulsa **GREEN/OK** para enviar la invitación. La otra radio debe aceptarla con **LEFT**. Ambos equipos deben estar en el mismo canal DMR digital, frecuencia, color code, ranura, contacto y formato SMS.

Para mover una pieza, usa **UP/DOWN/LEFT/RIGHT**, pulsa **OK** sobre la pieza, desplázate al destino y pulsa **OK** otra vez. El movimiento legal se aplica y, en modo online, se envía automáticamente como SMS `CHESS MOVE`. **SK1** cancela y reinicia la partida si se pierde la señal o quieres cambiar de rival. El ajedrez no funciona en FM analógica ni usa Meshtastic.

## English

This version adds two modes under **Menu → Chess**:

- **1 Player / Radio**: press **RIGHT** to select it, then **GREEN/OK** to start. You play White and the radio automatically replies as Black. This is local: it needs no PC, SMS, or second radio.
- **2 Players / Online**: press **LEFT** to select it. Enter the opponent's DMR ID and press **GREEN/OK** to send the invitation. The other radio accepts with **LEFT**. Both radios must use the same digital DMR channel, frequency, colour code, slot, contact, and SMS format.

To move a piece, use **UP/DOWN/LEFT/RIGHT**, press **OK** on the piece, move to the destination, and press **OK** again. Legal moves are applied and, online, sent automatically as `CHESS MOVE` SMS. Press **SK1** to cancel/reset a game after signal loss or before choosing another opponent. Chess does not work on analogue FM and does not use Meshtastic.

## Русский

В меню **Меню → Шахматы** доступны два режима:

- **1 Player / Radio**: нажмите **RIGHT**, затем **GREEN/OK**. Вы играете белыми, а радиостанция автоматически отвечает чёрными. Это локальная игра: компьютер, SMS и вторая радиостанция не нужны.
- **2 Players / Online**: нажмите **LEFT**. Введите DMR ID соперника и нажмите **GREEN/OK**, чтобы отправить приглашение. На второй радиостанции приглашение принимается кнопкой **LEFT**. Обе радиостанции должны использовать один цифровой DMR-канал, частоту, Color Code, слот, контакт и формат SMS.

Для хода перемещайте курсор кнопками **UP/DOWN/LEFT/RIGHT**, нажмите **OK** на фигуре, выберите конечную клетку и снова нажмите **OK**. В сетевой игре разрешённый ход автоматически отправляется как SMS `CHESS MOVE`. Кнопка **SK1** отменяет и сбрасывает игру. Аналоговый FM и Meshtastic не используются.

## 中文

在 **菜单 → 国际象棋** 中可以选择两种模式：

- **1 Player / Radio**：按 **RIGHT** 选择，再按 **GREEN/OK** 开始。玩家使用白方，电台自动使用黑方回复。这是本地游戏，不需要电脑、短信或第二台电台。
- **2 Players / Online**：按 **LEFT** 选择。输入对手的 DMR ID，按 **GREEN/OK** 发送邀请；另一台电台按 **LEFT** 接受。两台电台必须使用相同的数字 DMR 信道、频率、Color Code、时隙、联系人和短信格式。

移动棋子时使用 **UP/DOWN/LEFT/RIGHT** 移动光标，在棋子上按一次 **OK**，移动到目标格，再按一次 **OK**。在线模式下，合法棋步会自动作为 `CHESS MOVE` 短信发送。信号丢失或更换对手时按 **SK1** 取消并重置棋局。本功能不支持模拟 FM，也不使用 Meshtastic。

This is experimental firmware. Test with nearby radios before relying on it over distance. The chess-specific source remains subject to [MIURA-CHESS-LICENSE.txt](MIURA-CHESS-LICENSE.txt).
