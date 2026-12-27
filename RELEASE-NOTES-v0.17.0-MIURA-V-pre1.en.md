# OpenDMR 0.17.0 MIURA V — pre-release

This release adds experimental chess over private DMR SMS. It uses the selected DMR channel and its configured SMS format; it does not create a new frequency or use Meshtastic. Invitations, acceptances and moves are filtered by game ID and DMR ID, so unrelated games on the same channel are ignored. Use **Menu → Chess** and **SK1** to reset a game.

Full instructions: [chess-sms.en.md](chess-sms.en.md).
