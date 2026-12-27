# Chess over SMS — MIURA V

## Frequency and channel

Chess uses the **channel currently selected on the radio**. It does not create a new frequency and does not use Meshtastic. Both radios must use the same frequency and digital settings: DMR mode, colour code, slot and the other channel parameters.

The message is sent as a private SMS to the opponent's DMR ID and uses the DMR SMS format configured on the radio: DMR, Hytera or Motorola.

## How to play

1. Select the same DMR channel on both radios.
2. Open **Menu → Chess**.
3. Enter the opponent's DMR ID and press **LEFT/OK** to send the invitation.
4. The opponent receives the invitation and presses **LEFT/OK** to accept it.
5. The inviting radio plays White; the accepting radio plays Black.
6. Moves are exchanged only between the two DMR IDs associated with that game.

## Several games on one frequency

Every game has its own identifier. Messages belonging to another game or another player are ignored, even when they are received on the same channel.

## Reset a game

In **Menu → Chess**, press **SK1** to delete the current game. You can then start a new game if the signal was lost or if you want another opponent.

## Pre-release status

This version is experimental. Test it between two nearby radios before using it over distance.

## Moving a piece

During your turn, use **UP/DOWN/LEFT/RIGHT** to move the cursor across the board. Press **OK** to select the piece, move to the destination square, then press **OK** again. The firmware validates the move and automatically sends the `CHESS MOVE` SMS to the opponent.
