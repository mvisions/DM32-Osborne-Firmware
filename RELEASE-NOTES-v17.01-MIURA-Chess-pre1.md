# OpenDMR MIURA Chess Online 17.01 — pre-release

## Licencia / Licence / Лицензия / 许可证

El código original de MIURA Chess Online está cubierto por
[MIURA-CHESS-LICENSE.txt](MIURA-CHESS-LICENSE.txt). Su uso, modificación,
redistribución o incorporación a otro proyecto requiere autorización previa
por escrito. Esta restricción se aplica únicamente a la función de ajedrez y
no sustituye la licencia del resto de OpenDMR ni de los componentes de terceros.

## Español — guía completa

### Qué necesitas

1. Dos radios compatibles con el firmware MIURA Chess Online 17.01.
2. El firmware, el CPS y los parámetros de radio programados correctamente.
3. Un canal **digital DMR** seleccionado en las dos radios. Ambas deben usar la
   misma frecuencia, color code, ranura, grupo/contacto y formato SMS.
4. El DMR ID de cada jugador. No es necesario mantener la radio conectada al PC
   mientras se juega; el PC solo se usa para programar o actualizarla.

El ajedrez funciona mediante SMS privado DMR. No funciona en FM analógica, no
usa Meshtastic y no crea una frecuencia nueva: utiliza la frecuencia y el canal
que estén configurados y seleccionados en la radio.

### Iniciar una partida

1. Enciende las dos radios y selecciona el mismo canal DMR digital.
2. Comprueba que las radios pueden intercambiar SMS privados.
3. Abre **Menú → Ajedrez** en la radio que iniciará la partida.
4. Introduce o selecciona el DMR ID del rival y escribe el nombre que quieres
   mostrar como jugador.
5. Envía la invitación. La radio transmite automáticamente un mensaje
   `CHESS INVITE` con el identificador de partida y tu nombre.
6. En la radio del rival aparecerá la invitación. El rival debe comprobar que
   el nombre y el DMR ID son correctos y pulsar **Aceptar**.
7. La radio del rival envía automáticamente `CHESS ACCEPT` con su propio nombre.
   Desde ese momento ambas radios conocen el ID de partida, el DMR ID y el
   nombre del oponente. La partida comienza con blancas.

### Hacer un movimiento

1. Espera a que sea tu turno. La pantalla muestra el tablero, el color y el
   nombre del oponente.
2. Usa **UP**, **DOWN**, **LEFT** y **RIGHT** para mover el cursor por las 64
   casillas.
3. Coloca el cursor sobre la pieza que quieres mover y pulsa **OK** una vez.
   La pieza queda seleccionada.
4. Mueve el cursor hasta la casilla de destino.
5. Pulsa **OK** una segunda vez para confirmar.
6. El firmware valida el movimiento. Si es legal, actualiza el tablero y envía
   automáticamente al rival un SMS `CHESS MOVE` con el movimiento.
7. El rival recibe el movimiento, lo valida y actualiza su propio tablero.
   Después será su turno. Los movimientos ilegales no se envían.

### Partidas simultáneas y seguridad del filtro

Puede haber más personas jugando otras partidas en la misma frecuencia. La
radio ignora invitaciones, aceptaciones, movimientos y cancelaciones que no
coincidan con el DMR ID del oponente y el identificador de tu partida. Por eso
los mensajes de otros ajedrez no modifican tu tablero.

### Eliminar o reiniciar una partida

Dentro de **Menú → Ajedrez**, pulsa **SK1** para cancelar la partida actual.
La radio envía la cancelación al rival y borra el estado local. Usa esta opción
si se pierde la señal, si una radio se reinicia o si quieres jugar con otra
persona. Después puedes iniciar una nueva invitación.

### Solución de problemas

- Si no llega la invitación, revisa canal, frecuencia, color code, ranura,
  contacto y formato SMS en ambas radios.
- Si el rival no puede aceptar, comprueba que el DMR ID recibido sea el suyo y
  que no exista una partida antigua; pulsa **SK1** en ambos equipos y empieza de
  nuevo.
- Si un movimiento no llega, espera a recuperar cobertura DMR y verifica que
  siga siendo el turno correcto.
- Si la radio muestra mensajes de otra partida, es normal: el filtro los ignora.

Función experimental: prueba primero con dos radios cercanas antes de usarla a
distancia.

## English — complete guide

### Requirements

1. Two radios compatible with MIURA Chess Online 17.01.
2. Firmware, CPS and radio settings programmed correctly.
3. The same **digital DMR** channel selected on both radios. Both must use the
   same frequency, colour code, slot, group/contact and SMS format.
4. Each player's DMR ID. The radio does not need to stay connected to a PC
   during the game; a PC is only needed for programming or updating it.

Chess uses private DMR SMS. It does not work over analogue FM, does not use
Meshtastic and does not create a new frequency. It uses the configured and
selected radio channel and frequency.

### Start a game

1. Turn on both radios and select the same digital DMR channel.
2. Confirm that private SMS can be exchanged.
3. Open **Menu → Chess** on the radio that will start the game.
4. Enter or select the opponent's DMR ID and enter the player name to display.
5. Send the invitation. The radio automatically sends a `CHESS INVITE` message
   containing the game ID and your name.
6. The opponent sees the invitation, checks the name and DMR ID, and presses
   **Accept**.
7. The opponent's radio automatically sends `CHESS ACCEPT` with the opponent's
   own name. Both radios now know the game ID, opponent DMR ID and opponent
   name. White starts.

### Make a move

1. Wait for your turn. The display shows the board, colour and opponent name.
2. Use **UP**, **DOWN**, **LEFT** and **RIGHT** to move the cursor across the
   64 squares.
3. Place the cursor on the piece and press **OK** once to select it.
4. Move the cursor to the destination square.
5. Press **OK** a second time to confirm.
6. The firmware validates the move. If legal, it updates the board and
   automatically sends a `CHESS MOVE` SMS to the opponent.
7. The opponent validates and applies the move, then it becomes their turn.
   Illegal moves are not sent.

### Multiple games and filtering

Other players may use the same frequency for different games. The radio accepts
only packets matching the opponent DMR ID and your game ID. Messages belonging
to other games are ignored and cannot change your board.

### Delete or reset a game

In **Menu → Chess**, press **SK1** to cancel the current game. The radio sends
the cancellation and clears its local state. Use it after signal loss, a radio
reset, or when choosing another opponent, then send a new invitation.

### Troubleshooting

- If the invitation does not arrive, check channel, frequency, colour code,
  slot, contact and SMS format on both radios.
- If acceptance fails, verify the DMR ID and press **SK1** on both radios to
  clear any old game before trying again.
- If a move is not received, restore DMR coverage and verify whose turn it is.
- Messages from unrelated games are expected to be ignored.

This is an experimental feature. Test it with two nearby radios before using it
over a longer distance.

## Русский — полная инструкция

### Что требуется

1. Две радиостанции, совместимые с MIURA Chess Online 17.01.
2. Правильно загруженные прошивка, CPS и настройки радиостанции.
3. Один и тот же **цифровой DMR-канал** на обеих радиостанциях: одинаковые
   частота, Color Code, слот, группа/контакт и формат SMS.
4. DMR ID каждого игрока. Во время игры радиостанцию не нужно подключать к ПК;
   ПК нужен только для программирования или обновления.

Игра использует приватные SMS DMR. Аналоговый FM не поддерживается, Meshtastic
не используется и новая частота не создаётся. Используются выбранные канал и
частота радиостанции.

### Начало партии

1. Включите обе радиостанции и выберите один и тот же цифровой DMR-канал.
2. Проверьте обмен приватными SMS.
3. На радиостанции инициатора откройте **Меню → Шахматы**.
4. Введите или выберите DMR ID соперника и укажите имя игрока.
5. Отправьте приглашение. Радиостанция автоматически передаст `CHESS INVITE`
   с ID партии и вашим именем.
6. На радиостанции соперника появится приглашение. Соперник проверяет имя и
   DMR ID и нажимает **Принять**.
7. Радиостанция соперника автоматически отправит `CHESS ACCEPT` со своим
   именем. Теперь обе радиостанции знают ID партии, DMR ID и имя соперника.
   Первым ходят белые.

### Как сделать ход

1. Дождитесь своего хода. На экране видны доска, цвет и имя соперника.
2. Клавишами **UP**, **DOWN**, **LEFT**, **RIGHT** перемещайте курсор по 64
   клеткам.
3. Наведите курсор на фигуру и нажмите **OK** один раз.
4. Переместите курсор на конечную клетку.
5. Нажмите **OK** второй раз для подтверждения.
6. Прошивка проверит ход. Если ход допустим, доска обновится, а SMS
   `CHESS MOVE` автоматически отправится сопернику.
7. Радиостанция соперника проверит и применит ход; затем наступит его очередь.
   Недопустимые ходы не отправляются.

### Несколько партий на одной частоте

На одной частоте могут играть другие пары. Радиостанция принимает только
пакеты с DMR ID соперника и ID вашей партии. Сообщения других партий
игнорируются и не изменяют вашу доску.

### Удаление и сброс партии

В **Меню → Шахматы** нажмите **SK1**, чтобы отменить текущую партию.
Радиостанция отправит отмену сопернику и очистит локальное состояние. Это
нужно после потери сигнала, перезапуска или при выборе другого соперника.
Затем можно отправить новое приглашение.

### Если что-то не работает

- Если приглашение не приходит, проверьте канал, частоту, Color Code, слот,
  контакт и формат SMS.
- Если принятие не выполняется, проверьте DMR ID и нажмите **SK1** на обеих
  радиостанциях для удаления старой партии.
- Если ход не получен, восстановите DMR-покрытие и проверьте очередь хода.
- Сообщения других партий должны игнорироваться.

Функция экспериментальная. Сначала проверьте её на небольшом расстоянии.

## 中文 — 完整使用说明

### 使用条件

1. 两台兼容 MIURA Chess Online 17.01 的电台。
2. 已正确写入固件、CPS 和电台参数。
3. 两台电台选择同一个**数字 DMR 信道**，并使用相同的频率、Color Code、
   时隙、群组/联系人和 SMS 格式。
4. 两名玩家的 DMR ID。游戏过程中不需要连接电脑；电脑只用于写入或升级。

本功能使用 DMR 私人 SMS。模拟 FM 不支持本功能，不使用 Meshtastic，也不
创建新频率；它使用电台当前选择的信道和频率。

### 开始一局棋

1. 打开两台电台，选择相同的数字 DMR 信道。
2. 确认两台电台可以互相发送私人 SMS。
3. 在发起者电台打开 **菜单 → 国际象棋**。
4. 输入或选择对手的 DMR ID，并输入要显示的玩家姓名。
5. 发送邀请。电台会自动发送包含棋局 ID 和你姓名的 `CHESS INVITE`。
6. 对手电台会显示邀请。对手检查姓名和 DMR ID 后按 **接受**。
7. 对手电台自动发送带有对手姓名的 `CHESS ACCEPT`。两台电台现在都知道
   棋局 ID、对手 DMR ID 和对手姓名；白方先走。

### 走棋步骤

1. 等待自己的回合。屏幕显示棋盘、颜色和对手姓名。
2. 使用 **UP**、**DOWN**、**LEFT**、**RIGHT** 在 64 个格子之间移动光标。
3. 将光标放在要移动的棋子上，按一次 **OK** 选中棋子。
4. 将光标移动到目标格。
5. 再按一次 **OK** 确认移动。
6. 固件会检查走法。走法合法时，棋盘更新，并自动向对手发送 `CHESS MOVE`
   SMS。
7. 对手电台检查并应用该走法，然后轮到对手。非法走法不会发送。

### 同一频率上的多局棋

同一频率上可以同时存在其他棋局。电台只接受与当前对手 DMR ID 和本局
棋局 ID 相符的数据包。其他棋局的邀请、接受、走法和取消消息都会被忽略，
不会改变你的棋盘。

### 删除或重置棋局

在 **菜单 → 国际象棋** 中按 **SK1** 取消当前棋局。电台会向对手发送取消
消息并清除本地状态。信号丢失、电台重启或想更换对手时使用此功能，然后
可以重新发送邀请。

### 故障排查

- 收不到邀请时，检查两台电台的信道、频率、Color Code、时隙、联系人和
  SMS 格式。
- 无法接受时，检查 DMR ID，并在两台电台上按 **SK1** 清除旧棋局后重试。
- 收不到走法时，恢复 DMR 覆盖并确认当前轮到哪一方。
- 其他棋局的消息被忽略是正常现象。

此功能仍处于实验阶段，建议先用相距较近的两台电台进行测试。
