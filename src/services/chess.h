/* OpenDMR MIURA V: chess over SMS. */
#ifndef DM32_CHESS_H
#define DM32_CHESS_H

#include <stdbool.h>
#include <stdint.h>
#include "ui.h"

typedef enum {
    CHESS_IDLE = 0,
    CHESS_INVITE_SENT,
    CHESS_INVITE_RECEIVED,
    CHESS_ACTIVE,
    CHESS_SINGLE,
    CHESS_FINISHED,
} chess_state_t;

typedef enum { CHESS_WHITE = 0, CHESS_BLACK = 1 } chess_colour_t;

void chess_init(void);
chess_state_t chess_state(void);
uint32_t chess_game_id(void);
uint32_t chess_peer_id(void);
chess_colour_t chess_colour(void);
uint8_t chess_turn(void); /* 0 white, 1 black */
const char *chess_local_name(void);
const char *chess_peer_name(void);
const char *chess_board(void); /* 64 characters, a8..h1; '.' is empty */
extern const ui_screen_t chess_screen;

/* The UI uses these operations. Names are single SMS-safe words, max 15 chars. */
bool chess_invite(uint32_t peer, const char *local_name);
bool chess_accept(const char *local_name);
bool chess_single_start(const char *local_name);
bool chess_cancel(void);
bool chess_move(const char *uci); /* e2e4, promotion e7e8q */

/* Called by the SMS service. true means this was a chess packet and must not
 * be shown as a normal SMS, including packets for other games. */
bool chess_sms_received(uint32_t source, const char *text);

#endif
