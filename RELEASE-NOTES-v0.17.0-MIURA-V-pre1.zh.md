# OpenDMR 0.17.0 MIURA V — pre-release

此版本加入了通过 DMR 私有 SMS 进行国际象棋的实验功能。它使用当前选中的 DMR 信道和已配置的 SMS 格式，不会创建新频率，也不使用 Meshtastic。邀请、确认和棋步会通过棋局 ID 与 DMR ID 验证，因此同一信道上的其他棋局会被忽略。打开**菜单 → 国际象棋**，按 **SK1** 可以重置棋局。

完整说明：[chess-sms.zh.md](chess-sms.zh.md)。
