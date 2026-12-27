/* OpenDMR MIURA V: small, radio-friendly chess protocol over SMS. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "chess.h"
#include "sms.h"
#include "dmr_compat.h"
#include "codeplug.h"
#include "ui.h"
#include "text.h"
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "framebuffer.h"
#include "paint.h"
#include "sound.h"

#define CHESS_NAME_MAX 15
#define CHESS_TEXT_MAX 140

static struct {
    chess_state_t state;
    uint32_t game, peer;
    chess_colour_t colour;
    uint8_t turn, ply, result;
    char local[CHESS_NAME_MAX + 1], peer_name[CHESS_NAME_MAX + 1];
    char board[65];
} game;
static uint32_t next_game = 1;
static char invite_id[8];
static uint8_t invite_id_len;
static int8_t board_cursor;
static int8_t selected_square;
typedef enum { CHESS_MODE_ONLINE = 0, CHESS_MODE_SINGLE } chess_menu_mode_t;
static chess_menu_mode_t menu_mode;

typedef enum {
    CHESS_RESULT_NONE = 0,
    CHESS_RESULT_WIN,
    CHESS_RESULT_LOSS,
    CHESS_RESULT_DRAW,
} chess_result_t;

typedef enum {
    CHESS_POSITION_NORMAL = 0,
    CHESS_POSITION_CHECK,
    CHESS_POSITION_CHECKMATE,
    CHESS_POSITION_STALEMATE,
} chess_position_t;

#define CHESS_BOARD_X 8
#define CHESS_BOARD_Y 52
#define CHESS_CELL 28
#define CHESS_BOARD_FOOT_Y (CHESS_BOARD_Y + (8 * CHESS_CELL) + 4)
#define CHESS_AI_CAPTURE_REPLY_LIMIT 8
#define CHESS_AI_THINK_MS 3000U
#define CHESS_END_ANIMATION_STEP_MS 140U
#define CHESS_END_ANIMATION_FRAMES 18U

static bool ai_move_pending;
static bool ai_move_timer_armed;
static bool terminal_animation_active;
static bool terminal_animation_timer_armed;
static uint8_t terminal_animation_frame;
static const int16_t chess_victory_melody[] = {
    659, 130, 784, 130, 988, 180, 1319, 360, -1, -1
};

static bool chess_piece_is_white(char piece)
{
    return piece >= 'A' && piece <= 'Z';
}

static bool chess_own_piece(char piece)
{
    if (piece == '.') return false;
    return (game.colour == CHESS_WHITE) ? chess_piece_is_white(piece) : !chess_piece_is_white(piece);
}

/* Staunton-like silhouettes are drawn locally: the radio fonts do not contain
 * chess glyphs, and protocol letters are too easy to confuse on this screen. */
static void chess_draw_piece_base(int32_t cx, int32_t base_y, uint16_t colour)
{
    draw_fill_rect_rgb(cx - 6, base_y - 4, 12, 2, colour);
    draw_fill_rect_rgb(cx - 8, base_y - 2, 16, 2, colour);
    draw_fill_rect_rgb(cx - 10, base_y, 20, 3, colour);
}

static void chess_draw_piece_shape(int32_t cx, int32_t cy, char piece, uint16_t colour)
{
    const char type = (char)tolower((unsigned char)piece);
    const int32_t base_y = cy + 8;

    switch (type) {
    case 'p': /* pawn */
        draw_fill_circle_rgb(cx, cy - 7, 3 * 4, colour);
        draw_fill_rect_rgb(cx - 2, cy - 4, 4, 3, colour);
        draw_fill_rect_rgb(cx - 3, cy - 1, 6, 4, colour);
        draw_fill_rect_rgb(cx - 5, cy + 3, 10, 3, colour);
        chess_draw_piece_base(cx, base_y, colour);
        break;
    case 'r': /* rook */
        draw_fill_rect_rgb(cx - 8, cy - 11, 4, 5, colour);
        draw_fill_rect_rgb(cx - 2, cy - 11, 4, 5, colour);
        draw_fill_rect_rgb(cx + 4, cy - 11, 4, 5, colour);
        draw_fill_rect_rgb(cx - 8, cy - 6, 16, 2, colour);
        draw_fill_rect_rgb(cx - 7, cy - 4, 14, 10, colour);
        draw_fill_rect_rgb(cx - 9, cy + 4, 18, 2, colour);
        chess_draw_piece_base(cx, base_y, colour);
        break;
    case 'n': /* horse head in profile, facing right */
        draw_fill_rect_rgb(cx - 8, cy + 1, 13, 7, colour);
        draw_fill_rect_rgb(cx - 6, cy - 4, 10, 7, colour);
        draw_fill_rect_rgb(cx - 3, cy - 8, 8, 6, colour);
        draw_fill_rect_rgb(cx - 1, cy - 12, 4, 6, colour);
        draw_fill_rect_rgb(cx + 2, cy - 8, 6, 4, colour);
        draw_fill_rect_rgb(cx + 6, cy - 6, 3, 3, colour);
        draw_line_rgb(cx - 5, cy - 7, cx - 8, cy - 1, colour, true);
        draw_line_rgb(cx - 8, cy - 1, cx - 5, cy + 3, colour, true);
        chess_draw_piece_base(cx, base_y, colour);
        break;
    case 'b': /* bishop */
        draw_fill_circle_rgb(cx, cy - 10, 2 * 4, colour);
        draw_fill_rect_rgb(cx - 2, cy - 9, 4, 3, colour);
        draw_fill_rect_rgb(cx - 4, cy - 6, 8, 3, colour);
        draw_fill_rect_rgb(cx - 5, cy - 3, 10, 4, colour);
        draw_fill_rect_rgb(cx - 6, cy + 1, 12, 5, colour);
        chess_draw_piece_base(cx, base_y, colour);
        break;
    case 'q': /* queen */
        draw_fill_circle_rgb(cx - 7, cy - 8, 2 * 4, colour);
        draw_fill_circle_rgb(cx, cy - 11, 2 * 4, colour);
        draw_fill_circle_rgb(cx + 7, cy - 8, 2 * 4, colour);
        draw_line_rgb(cx - 7, cy - 7, cx - 5, cy - 3, colour, true);
        draw_line_rgb(cx, cy - 10, cx, cy - 3, colour, true);
        draw_line_rgb(cx + 7, cy - 7, cx + 5, cy - 3, colour, true);
        draw_fill_rect_rgb(cx - 8, cy - 3, 16, 3, colour);
        draw_fill_rect_rgb(cx - 7, cy, 14, 5, colour);
        draw_fill_rect_rgb(cx - 6, cy + 5, 12, 2, colour);
        chess_draw_piece_base(cx, base_y, colour);
        break;
    case 'k': /* king */
        draw_fill_rect_rgb(cx - 1, cy - 12, 3, 9, colour);
        draw_fill_rect_rgb(cx - 5, cy - 9, 11, 3, colour);
        draw_fill_rect_rgb(cx - 5, cy - 5, 11, 3, colour);
        draw_fill_rect_rgb(cx - 6, cy - 2, 12, 8, colour);
        chess_draw_piece_base(cx, base_y, colour);
        break;
    default:
        break;
    }
}

static void chess_draw_piece(int32_t cx, int32_t cy, char piece, uint16_t colour, uint16_t outline)
{
    /* A contrasting edge keeps the ivory and ebony pieces crisp on wood tones. */
    chess_draw_piece_shape(cx - 1, cy, piece, outline);
    chess_draw_piece_shape(cx + 1, cy, piece, outline);
    chess_draw_piece_shape(cx, cy - 1, piece, outline);
    chess_draw_piece_shape(cx, cy + 1, piece, outline);
    chess_draw_piece_shape(cx, cy, piece, colour);

    if (tolower((unsigned char)piece) == 'n') {
        draw_fill_circle_rgb(cx + 3, cy - 6, 4, outline);
    } else if (tolower((unsigned char)piece) == 'b') {
        draw_line_rgb(cx - 1, cy - 6, cx + 2, cy - 3, outline, true);
    }
}

static uint16_t chess_piece_colour(char piece)
{
    bool white = piece >= 'A' && piece <= 'Z';
    return white ? paint_rgb(0xF2E9D8) : paint_rgb(0x282522);
}

static uint16_t chess_piece_outline_colour(char piece)
{
    bool white = piece >= 'A' && piece <= 'Z';
    return white ? paint_rgb(0x493A2D) : paint_rgb(0xE2D1AE);
}

static void chess_square_uci(int square, char *uci)
{
    int file = square % 8;
    int rank = square / 8;
    uci[0] = (char)('a' + file);
    uci[1] = (char)('8' - rank);
    uci[2] = 0;
}

static void board_reset(void)
{
    static const char initial[] = "rnbqkbnrpppppppp................................PPPPPPPPRNBQKBNR";
    memcpy(game.board, initial, 64);
    game.board[64] = 0;
    game.turn = CHESS_WHITE;
    game.ply = 0;
    game.result = CHESS_RESULT_NONE;
    ai_move_pending = false;
    ai_move_timer_armed = false;
    terminal_animation_active = false;
    terminal_animation_timer_armed = false;
    terminal_animation_frame = 0;
}

static void word_copy(char *dst, size_t size, const char *src)
{
    size_t n = 0;
    while (src[n] && n + 1 < size && (isalnum((unsigned char)src[n]) || src[n] == '_' || src[n] == '-')) n++;
    memcpy(dst, src, n);
    dst[n] = 0;
}

void chess_init(void)
{
    memset(&game, 0, sizeof(game));
    game.state = CHESS_IDLE;
    board_cursor = 0;
    selected_square = -1;
    menu_mode = CHESS_MODE_ONLINE;
    board_reset();
    invite_id_len = 0;
    invite_id[0] = 0;
}

chess_state_t chess_state(void) { return game.state; }
uint32_t chess_game_id(void) { return game.game; }
uint32_t chess_peer_id(void) { return game.peer; }
chess_colour_t chess_colour(void) { return game.colour; }
uint8_t chess_turn(void) { return game.turn; }
const char *chess_local_name(void) { return game.local; }
const char *chess_peer_name(void) { return game.peer_name; }
const char *chess_board(void) { return game.board; }

static bool sendf(uint32_t peer, const char *fmt, ...)
{
    char text[CHESS_TEXT_MAX + 1];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    return n > 0 && n < (int)sizeof(text) && sms_send(peer, false, NULL, text);
}

bool chess_invite(uint32_t peer, const char *local_name)
{
    if (game.state != CHESS_IDLE || peer == 0 || !local_name || !local_name[0]) return false;
    word_copy(game.local, sizeof(game.local), local_name);
    if (!game.local[0]) return false;
    game.peer = peer;
    game.game = (++next_game == 0) ? ++next_game : next_game;
    game.colour = CHESS_WHITE;
    board_reset();
    if (!sendf(peer, "CHESS INVITE %lu %s W", (unsigned long)game.game, game.local)) return false;
    game.state = CHESS_INVITE_SENT;
    return true;
}

bool chess_accept(const char *local_name)
{
    if (game.state != CHESS_INVITE_RECEIVED || !local_name || !local_name[0]) return false;
    word_copy(game.local, sizeof(game.local), local_name);
    if (!game.local[0] || !sendf(game.peer, "CHESS ACCEPT %lu %s B", (unsigned long)game.game, game.local)) return false;
    game.colour = CHESS_BLACK;
    game.state = CHESS_ACTIVE;
    return true;
}

bool chess_single_start(const char *local_name)
{
    if (game.state != CHESS_IDLE || !local_name || !local_name[0]) return false;
    word_copy(game.local, sizeof(game.local), local_name);
    if (!game.local[0]) return false;
    game.peer = 0;
    game.game = (++next_game == 0) ? ++next_game : next_game;
    game.colour = CHESS_WHITE;
    word_copy(game.peer_name, sizeof(game.peer_name), "RADIO");
    board_reset();
    selected_square = -1;
    game.state = CHESS_SINGLE;
    return true;
}

bool chess_cancel(void)
{
    if (game.state == CHESS_IDLE) return false;
    ui_timer_stop();
    ai_move_pending = false;
    if (game.peer) (void)sendf(game.peer, "CHESS CANCEL %lu", (unsigned long)game.game);
    chess_init();
    return true;
}

static int square(const char *s)
{
    if (!s || s[0] < 'a' || s[0] > 'h' || s[1] < '1' || s[1] > '8' || s[2]) return -1;
    return (7 - (s[1] - '1')) * 8 + (s[0] - 'a');
}

static bool clear_path(const char board[65], int from, int to, int dx, int dy)
{
    int x = from % 8, y = from / 8;
    int tx = to % 8, ty = to / 8;
    int steps = abs(tx - x) > abs(ty - y) ? abs(tx - x) : abs(ty - y);

    if (!steps || (dx == 0 && dy == 0)) return false;
    if (dx != 0 && dx != 1 && dx != -1) return false;
    if (dy != 0 && dy != 1 && dy != -1) return false;
    for (int step = 1; step < steps; step++) {
        x += dx;
        y += dy;
        if (x < 0 || x >= 8 || y < 0 || y >= 8) return false;
        if (board[y * 8 + x] != '.') return false;
    }
    return true;
}

/* Squares attacked by pawns include empty diagonals; that distinction matters
 * when checking whether a king may move onto a square. */
static bool piece_attacks_square(const char board[65], int from, int to)
{
    char piece = board[from];
    if (piece == '.' || from == to) return false;
    int dx = (to % 8) - (from % 8), dy = (to / 8) - (from / 8);
    int ax = abs(dx), ay = abs(dy);
    bool white = chess_piece_is_white(piece);

    switch (tolower((unsigned char)piece)) {
    case 'p': return ax == 1 && dy == (white ? -1 : 1);
    case 'n': return (ax == 1 && ay == 2) || (ax == 2 && ay == 1);
    case 'b':
        return ax == ay && clear_path(board, from, to,
                                      (dx > 0) - (dx < 0), (dy > 0) - (dy < 0));
    case 'r':
        return (dx == 0 || dy == 0) && clear_path(board, from, to,
                                                  (dx > 0) - (dx < 0), (dy > 0) - (dy < 0));
    case 'q':
        return ((ax == ay) || dx == 0 || dy == 0) && clear_path(board, from, to,
                                                                 (dx > 0) - (dx < 0), (dy > 0) - (dy < 0));
    case 'k': return ax <= 1 && ay <= 1;
    default: return false;
    }
}

static bool square_attacked(const char board[65], int target, bool by_white)
{
    for (int from = 0; from < 64; from++) {
        char piece = board[from];
        if (piece == '.' || chess_piece_is_white(piece) != by_white) continue;
        if (piece_attacks_square(board, from, target)) return true;
    }
    return false;
}

static int king_square(const char board[65], bool white)
{
    char king = white ? 'K' : 'k';
    for (int i = 0; i < 64; i++) {
        if (board[i] == king) return i;
    }
    return -1;
}

static bool side_in_check(const char board[65], bool white)
{
    int king = king_square(board, white);
    return king < 0 || square_attacked(board, king, !white);
}

static bool move_geometry(const char board[65], int from, int to)
{
    char piece = board[from], target = board[to];
    if (from == to || piece == '.') return false;
    bool white = chess_piece_is_white(piece);
    if (target != '.' && (chess_piece_is_white(target) == white ||
                          tolower((unsigned char)target) == 'k')) return false;

    if (tolower((unsigned char)piece) == 'p') {
        int fx = from % 8, fy = from / 8, tx = to % 8, ty = to / 8;
        int dx = tx - fx, dy = ty - fy;
        int step = white ? -1 : 1, start = white ? 6 : 1;
        if (dx == 0 && target == '.' && dy == step) return true;
        if (dx == 0 && target == '.' && fy == start && dy == 2 * step &&
            board[(fy + step) * 8 + fx] == '.') return true;
        return abs(dx) == 1 && dy == step && target != '.';
    }
    return piece_attacks_square(board, from, to);
}

static bool legal_move_on(const char board[65], int from, int to, bool white)
{
    if (from < 0 || from >= 64 || to < 0 || to >= 64 ||
        board[from] == '.' || chess_piece_is_white(board[from]) != white ||
        !move_geometry(board, from, to)) return false;

    char after[65];
    memcpy(after, board, sizeof(after));
    char piece = after[from];
    if (tolower((unsigned char)piece) == 'p' && (to / 8 == 0 || to / 8 == 7)) {
        piece = white ? 'Q' : 'q';
    }
    after[to] = piece;
    after[from] = '.';
    int king = king_square(after, white);
    return king >= 0 && !square_attacked(after, king, !white);
}

static bool legal_geometry(int from, int to)
{
    return legal_move_on(game.board, from, to, game.turn == CHESS_WHITE);
}

static bool side_has_legal_move(const char board[65], bool white)
{
    for (int from = 0; from < 64; from++) {
        if (board[from] == '.' || chess_piece_is_white(board[from]) != white) continue;
        for (int to = 0; to < 64; to++) {
            if (legal_move_on(board, from, to, white)) return true;
        }
    }
    return false;
}

static chess_position_t position_status(const char board[65], bool white_to_move)
{
    bool checked = side_in_check(board, white_to_move);
    if (side_has_legal_move(board, white_to_move)) {
        return checked ? CHESS_POSITION_CHECK : CHESS_POSITION_NORMAL;
    }
    return checked ? CHESS_POSITION_CHECKMATE : CHESS_POSITION_STALEMATE;
}

static bool finish_if_terminal(void)
{
    chess_position_t status = position_status(game.board, game.turn == CHESS_WHITE);

    if (status == CHESS_POSITION_CHECKMATE) {
        game.result = (game.turn == game.colour) ? CHESS_RESULT_LOSS : CHESS_RESULT_WIN;
    } else if (status == CHESS_POSITION_STALEMATE) {
        game.result = CHESS_RESULT_DRAW;
    } else {
        return false;
    }

    game.state = CHESS_FINISHED;
    ai_move_pending = false;
    ai_move_timer_armed = false;
    terminal_animation_active = true;
    terminal_animation_timer_armed = false;
    terminal_animation_frame = 0;
    if (game.result == CHESS_RESULT_WIN) sound_play(chess_victory_melody);
    return true;
}

static void start_pending_chess_timer(void)
{
    if (game.state == CHESS_SINGLE && ai_move_pending && !ai_move_timer_armed &&
        game.turn != game.colour) {
        ai_move_timer_armed = true;
        ui_timer_start(CHESS_AI_THINK_MS);
    } else if (game.state == CHESS_FINISHED && terminal_animation_active &&
               !terminal_animation_timer_armed) {
        terminal_animation_timer_armed = true;
        ui_timer_start(CHESS_END_ANIMATION_STEP_MS);
    }
}

static bool apply_move(const char *uci)
{
    char a[3] = {0}, b[3] = {0};
    size_t length;
    if (!uci || (length = strlen(uci)) < 4 || length > 5) return false;
    a[0] = uci[0]; a[1] = uci[1]; b[0] = uci[2]; b[1] = uci[3];
    int from = square(a), to = square(b);
    if (from < 0 || to < 0) return false;
    char piece = game.board[from];
    if (piece == '.' || ((chess_piece_is_white(piece) ? CHESS_WHITE : CHESS_BLACK) != game.turn)) return false;

    bool promotes = tolower((unsigned char)piece) == 'p' && (to / 8 == 0 || to / 8 == 7);
    if (length == 5 && !promotes) return false;
    char promotion = (length == 5) ? (char)tolower((unsigned char)uci[4]) : 'q';
    if (promotes && promotion != 'q' && promotion != 'r' && promotion != 'b' && promotion != 'n') return false;
    if (!legal_move_on(game.board, from, to, game.turn == CHESS_WHITE)) return false;
    if (promotes) piece = (game.turn == CHESS_WHITE) ? (char)toupper((unsigned char)promotion) : promotion;

    game.board[to] = piece;
    game.board[from] = '.';
    game.turn ^= 1;
    game.ply++;
    return true;
}

static int chess_piece_value(char piece)
{
    switch (tolower((unsigned char)piece)) {
    case 'p': return 100;
    case 'n': return 320;
    case 'b': return 330;
    case 'r': return 500;
    case 'q': return 900;
    case 'k': return 20000;
    default: return 0;
    }
}

/* Positive values favour the radio's black side.  This is intentionally a
 * compact evaluator: it is strong enough to stop choosing the first move,
 * while keeping the response time reasonable on the handheld CPU. */
static int chess_ai_score(void)
{
    int score = 0;
    for (int i = 0; i < 64; i++) {
        char p = game.board[i];
        int value = chess_piece_value(p);
        if (p >= 'a' && p <= 'z') score += value;
        else if (p >= 'A' && p <= 'Z') score -= value;
        if (p != '.') {
            int file = i % 8, rank = i / 8;
            int centre = 3 - abs(3 - file) + 3 - abs(3 - rank);
            score += (p >= 'a' && p <= 'z') ? centre * 3 : -centre * 3;
        }
    }
    return score;
}

static bool chess_ai_move(void)
{
    char root_board[sizeof(game.board)], candidate[6], best[6] = {0};
    uint8_t root_turn = game.turn, root_ply = game.ply;
    int best_score = -0x7fffffff;
    memcpy(root_board, game.board, sizeof(root_board));

    /* Search every legal black move.  A black capture gets a tactical bonus;
     * then inspect legal white captures and score the resulting position so
     * obvious blunders are avoided. */
    for (int from = 0; from < 64; from++) {
        if (game.board[from] < 'a' || game.board[from] > 'z') continue;
        for (int to = 0; to < 64; to++) {
            char captured = game.board[to];
            chess_square_uci(from, candidate);
            chess_square_uci(to, candidate + 2);
            if (!apply_move(candidate)) continue;

            int score = chess_ai_score();
            if (captured >= 'A' && captured <= 'Z') {
                score += chess_piece_value(captured) * 2;
            }
            int file = to % 8, rank = to / 8;
            score += (3 - abs(3 - file) + 3 - abs(3 - rank)) * 4;

            char position[sizeof(game.board)];
            uint8_t position_turn = game.turn, position_ply = game.ply;
            memcpy(position, game.board, sizeof(position));
            unsigned capture_replies = 0;
            // This search runs in the UI event path. Bound the tactical reply
            // work so open lines (e.g. after a long bishop move) cannot stall
            // key handling on the radio's small CPU.
            for (int white_from = 0; (white_from < 64) &&
                 (capture_replies < CHESS_AI_CAPTURE_REPLY_LIMIT); white_from++) {
                if (game.board[white_from] < 'A' || game.board[white_from] > 'Z') continue;
                for (int white_to = 0; (white_to < 64) &&
                     (capture_replies < CHESS_AI_CAPTURE_REPLY_LIMIT); white_to++) {
                    if (game.board[white_to] < 'a' || game.board[white_to] > 'z') continue;
                    char white_move[6];
                    chess_square_uci(white_from, white_move);
                    chess_square_uci(white_to, white_move + 2);
                    if (!apply_move(white_move)) continue;
                    capture_replies++;
                    int reply_score = chess_ai_score();
                    if (reply_score < score) score = reply_score;
                    memcpy(game.board, position, sizeof(game.board));
                    game.turn = position_turn;
                    game.ply = position_ply;
                }
            }

            /* Restore the root position before considering the next move. */
            memcpy(game.board, root_board, sizeof(game.board));
            game.turn = root_turn;
            game.ply = root_ply;

            /* The small tie-breaker prevents identical opening choices when
             * several moves have the same evaluation. */
            score = score * 32 + ((from * 13 + to * 7 + root_ply * 11) % 31);
            if (best[0] == 0 || score > best_score) {
                best_score = score;
                memcpy(best, candidate, sizeof(best));
            }
        }
    }
    if (!best[0]) return false;
    return apply_move(best);
}

bool chess_move(const char *uci)
{
    char board_before[sizeof(game.board)];
    uint8_t turn_before, ply_before;

    if ((game.state != CHESS_ACTIVE && game.state != CHESS_SINGLE) || game.turn != game.colour) return false;
    memcpy(board_before, game.board, sizeof(board_before));
    turn_before = game.turn;
    ply_before = game.ply;
    if (!apply_move(uci)) return false;
    if (game.state == CHESS_SINGLE) {
        if (!finish_if_terminal()) {
            ai_move_pending = true;
        }
        start_pending_chess_timer();
        return true;
    }
    /* Never leave the local board one move ahead when the SMS could not be
     * queued.  Otherwise the next valid move is rejected as out of sequence. */
    if (!sendf(game.peer, "CHESS MOVE %lu %u %s", (unsigned long)game.game, (unsigned)game.ply, uci)) {
        memcpy(game.board, board_before, sizeof(game.board));
        game.turn = turn_before;
        game.ply = ply_before;
        return false;
    }
    (void)finish_if_terminal();
    start_pending_chess_timer();
    return true;
}

bool chess_sms_received(uint32_t source, const char *text)
{
    unsigned long id, ply;
    char command[12], name[CHESS_NAME_MAX + 1], colour[2], move[6];
    if (!text || strncmp(text, "CHESS ", 6) != 0) return false;
    if (sscanf(text, "CHESS %11s", command) != 1) return true;
    if (!strcmp(command, "INVITE") && sscanf(text, "CHESS INVITE %lu %15s %1s", &id, name, colour) == 3) {
        if (game.state == CHESS_IDLE && (colour[0] == 'W' || colour[0] == 'B')) {
            game.state = CHESS_INVITE_RECEIVED; game.game = (uint32_t)id; game.peer = source;
            game.colour = (colour[0] == 'W') ? CHESS_BLACK : CHESS_WHITE;
            word_copy(game.peer_name, sizeof(game.peer_name), name); board_reset();
            ui_notify_text(TEXT_CHESS, game.peer_name, UI_NOTICE_MAIL, 5000);
        }
    } else if (!strcmp(command, "ACCEPT") && sscanf(text, "CHESS ACCEPT %lu %15s %1s", &id, name, colour) == 3) {
        if (game.state == CHESS_INVITE_SENT && source == game.peer && id == game.game && colour[0] == 'B') {
            word_copy(game.peer_name, sizeof(game.peer_name), name); game.state = CHESS_ACTIVE;
            ui_notify(TEXT_CHESS, TEXT_CHESS_ACCEPTED, UI_NOTICE_OK, 3000);
        }
    } else if (!strcmp(command, "MOVE") && sscanf(text, "CHESS MOVE %lu %lu %5s", &id, &ply, move) == 3) {
        if (game.state == CHESS_ACTIVE && source == game.peer && id == game.game && ply == game.ply + 1 &&
            game.turn != game.colour && apply_move(move)) {
            if (!finish_if_terminal()) ui_notify(TEXT_CHESS, TEXT_CHESS_MOVE, UI_NOTICE_INFO, 2000);
            /* SMS reception runs outside the screen event handler.  Post a
             * data event so the board is redrawn immediately instead of
             * waiting for a later key/timer refresh. */
            ui_event_t ev = {.type = UI_EVENT_DATA, .what = UI_DATA_SMS};
            ui_post(&ev);
        }
    } else if (!strcmp(command, "CANCEL") && sscanf(text, "CHESS CANCEL %lu", &id) == 1) {
        if (id == game.game && source == game.peer) chess_init();
    }
    return true;
}

static void chess_draw_terminal_animation(void)
{
    bool won = game.result == CHESS_RESULT_WIN;
    uint16_t banner_colour = won
        ? paint_rgb(((terminal_animation_frame / 3) & 1) ? 0xB99032 : 0x26724D)
        : paint_rgb(((terminal_animation_frame / 3) & 1) ? 0x963E45 : 0x60333A);
    const char *result = won ? "HAS GANADO" :
                         (game.result == CHESS_RESULT_LOSS) ? "HAS PERDIDO" : "TABLAS";
    const char *headline = (game.result == CHESS_RESULT_DRAW) ? "TABLAS" : "JAQUE MATE";

    draw_fill_rect_rgb(36, 132, 168, 52, banner_colour);
    draw_text(FB_WIDTH / 2, 139, headline, &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_WHITE);
    draw_text(FB_WIDTH / 2, 158, result, &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_WHITE);

    for (int i = 0; i < 8; i++) {
        int32_t x = 16 + (int32_t)((terminal_animation_frame * 13 + i * 29) % 208);
        int32_t y = 58 + (int32_t)((i * 31 + terminal_animation_frame * 9) % 205);
        if (won) {
            draw_fill_circle(x, y, ((i + terminal_animation_frame) & 1) ? 12 : 8,
                             (i & 1) ? THEME_COLOUR_WARNING : THEME_COLOUR_ACCENT);
        } else {
            uint16_t fragment_colour = paint_rgb(0xC56C68);
            draw_line_rgb(x - 3, y - 3, x + 3, y + 3, fragment_colour, false);
            draw_line_rgb(x - 3, y + 3, x + 3, y - 3, fragment_colour, false);
        }
    }
}

static void chess_screen_draw(void)
{
    char line1[64], line2[64];
    const uint16_t square_light = paint_rgb(0xD7BD91);
    const uint16_t square_dark = paint_rgb(0x76513A);
    const theme_colour_t square_focus = THEME_COLOUR_ACCENT;
    const theme_colour_t move_marker = THEME_COLOUR_WARNING;
    const char *state = (game.state == CHESS_IDLE) ? "No game" :
                        (game.state == CHESS_INVITE_SENT) ? "Invitation sent" :
                        (game.state == CHESS_INVITE_RECEIVED) ? "Invitation received" : "Active";
    bars_draw_title(text(TEXT_CHESS), NULL);
    if (game.state != CHESS_ACTIVE && game.state != CHESS_SINGLE && game.state != CHESS_FINISHED) {
        snprintf(line1, sizeof(line1), "%s", state);
        if (game.state == CHESS_INVITE_RECEIVED) {
            snprintf(line2, sizeof(line2), "%s  LEFT: aceptar", game.peer_name);
        } else if (game.state == CHESS_INVITE_SENT) {
            snprintf(line2, sizeof(line2), "%s  #%lu", game.peer_name, (unsigned long)game.game);
        } else if (invite_id[0]) {
            snprintf(line2, sizeof(line2), "ID %s  GREEN: send", invite_id);
        } else if (menu_mode == CHESS_MODE_SINGLE) {
            snprintf(line1, sizeof(line1), "1 PLAYER / RADIO");
            snprintf(line2, sizeof(line2), "GREEN: start  L/R: choose");
        } else {
            snprintf(line1, sizeof(line1), "2 PLAYERS / ONLINE");
            snprintf(line2, sizeof(line2), "Type ID, then GREEN  L/R: choose");
        }
        list_view_draw_text(line1, line2, THEME_COLOUR_TEXT);
        return;
    }

    snprintf(line1, sizeof(line1), "%s / %s", game.local, game.peer_name);
    if (game.state == CHESS_FINISHED) {
        if (game.result == CHESS_RESULT_WIN) snprintf(line2, sizeof(line2), "Jaque mate: has ganado");
        else if (game.result == CHESS_RESULT_LOSS) snprintf(line2, sizeof(line2), "Jaque mate: has perdido");
        else snprintf(line2, sizeof(line2), "Tablas por ahogado");
    } else if (side_in_check(game.board, game.turn == CHESS_WHITE)) {
        if (game.turn == game.colour) snprintf(line2, sizeof(line2), "Jaque: defiende tu rey");
        else snprintf(line2, sizeof(line2), "Jaque al %s", (game.state == CHESS_SINGLE) ? "RADIO" : "rival");
    } else if (game.turn == game.colour) {
        snprintf(line2, sizeof(line2), "%s", selected_square >= 0 ? "OK: destino" : "Tu turno");
    } else {
        snprintf(line2, sizeof(line2), "%s", (game.state == CHESS_SINGLE) ? "RADIO pensando" : "Rival pensando");
    }
    draw_text(CHESS_BOARD_X, 36, line1, &font_roboto12, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
    draw_text(FB_WIDTH - CHESS_BOARD_X, 36, line2, &font_roboto12, FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_LABEL);

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            int index = (row * 8) + col;
            bool selected = (index == selected_square);
            bool cursor = (index == board_cursor);
            int32_t cell_x = CHESS_BOARD_X + (col * CHESS_CELL);
            int32_t cell_y = CHESS_BOARD_Y + (row * CHESS_CELL);
            bool destination = (game.state == CHESS_ACTIVE || game.state == CHESS_SINGLE) &&
                               selected_square >= 0 && game.turn == game.colour &&
                               index != selected_square && legal_geometry(selected_square, index);
            if (selected || cursor) {
                draw_fill_rect(cell_x, cell_y, CHESS_CELL, CHESS_CELL, square_focus);
            } else {
                paint_fill(cell_x, cell_y, CHESS_CELL, CHESS_CELL,
                           ((row + col) & 1) ? square_dark : square_light, FB_ALPHA_OPAQUE);
            }
            if (destination) {
                theme_colour_t marker = cursor ? THEME_COLOUR_WHITE : move_marker;
                int32_t center_x = cell_x + (CHESS_CELL / 2);
                int32_t center_y = cell_y + (CHESS_CELL / 2);
                if (game.board[index] == '.') {
                    draw_fill_circle(center_x, center_y, 2 * 4, marker);
                } else {
                    /* Ring the target piece for a capture without covering its silhouette. */
                    draw_ring(center_x, center_y, 11 * 4, 2 * 4, marker);
                }
            }
            if (game.board[index] != '.') {
                uint16_t piece_colour = chess_piece_colour(game.board[index]);
                uint16_t outline_colour = chess_piece_outline_colour(game.board[index]);
                chess_draw_piece(CHESS_BOARD_X + (col * CHESS_CELL) + (CHESS_CELL / 2),
                                 CHESS_BOARD_Y + (row * CHESS_CELL) + (CHESS_CELL / 2),
                                 game.board[index], piece_colour, outline_colour);
            }
        }
    }
    if (terminal_animation_active) chess_draw_terminal_animation();
    snprintf(line1, sizeof(line1), "%c%c  %s", (char)('a' + (board_cursor % 8)),
             (char)('8' - (board_cursor / 8)),
             (selected_square >= 0) ? "move cursor, OK to place" : "move cursor, OK to pick");
    draw_text(CHESS_BOARD_X, CHESS_BOARD_FOOT_Y, line1, &font_roboto12, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    draw_text(FB_WIDTH - CHESS_BOARD_X, CHESS_BOARD_FOOT_Y, "SK1: reset", &font_roboto12, FONT_ALIGN_RIGHT,
              THEME_COLOUR_TEXT_LABEL);
}

static void chess_screen_enter(void *arg)
{
    (void)arg;
    start_pending_chess_timer();
}

static void chess_screen_leave(void)
{
    ai_move_timer_armed = false;
    terminal_animation_timer_armed = false;
}

static bool chess_screen_handle(const ui_event_t *ev)
{
    int digit;
    if (ev->type == UI_EVENT_TIMER) {
        if (game.state == CHESS_SINGLE && ai_move_pending && ai_move_timer_armed) {
            ai_move_pending = false;
            ai_move_timer_armed = false;
            if (!finish_if_terminal() && chess_ai_move()) {
                (void)finish_if_terminal();
            }
            start_pending_chess_timer();
            return true;
        }
        if (game.state == CHESS_FINISHED && terminal_animation_active && terminal_animation_timer_armed) {
            terminal_animation_timer_armed = false;
            if (++terminal_animation_frame >= CHESS_END_ANIMATION_FRAMES) {
                terminal_animation_active = false;
            } else {
                start_pending_chess_timer();
            }
            return true;
        }
        return false;
    }
    start_pending_chess_timer();
    if (ev->type == UI_EVENT_KEY_RELEASE && game.state == CHESS_IDLE &&
        (digit = ui_key_digit(ev->key)) >= 0) {
        menu_mode = CHESS_MODE_ONLINE;
        if (invite_id_len < sizeof(invite_id) - 1) {
            invite_id[invite_id_len++] = (char)('0' + digit);
            invite_id[invite_id_len] = 0;
        }
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS || ev->type == UI_EVENT_KEY_REPEAT) &&
        (game.state == CHESS_ACTIVE || game.state == CHESS_SINGLE) && game.turn == game.colour) {
        int row = board_cursor / 8;
        int col = board_cursor % 8;
        if (ev->key == UI_KEY_UP) row = (row + 7) % 8;
        else if (ev->key == UI_KEY_DOWN) row = (row + 1) % 8;
        else if (ev->key == UI_KEY_LEFT) col = (col + 7) % 8;
        else if (ev->key == UI_KEY_RIGHT) col = (col + 1) % 8;
        else if (ev->key == UI_KEY_GREEN) {
            if (selected_square < 0) {
                if (chess_own_piece(game.board[board_cursor])) selected_square = board_cursor;
            } else {
                char from[3], to[3], uci[6];
                chess_square_uci(selected_square, from);
                chess_square_uci(board_cursor, to);
                snprintf(uci, sizeof(uci), "%s%s", from, to);
                bool geometry_ok = legal_geometry(selected_square, board_cursor);
                if (chess_move(uci)) {
                    selected_square = -1;
                } else if (chess_own_piece(game.board[board_cursor])) {
                    // A second OK on another friendly piece is a re-selection,
                    // not a failed move to that occupied square.
                    selected_square = board_cursor;
                } else if (!geometry_ok && (tolower((unsigned char)game.board[selected_square]) == 'b')) {
                    (void)ui_notify_text(TEXT_CHESS, "Alfil: diagonal libre, sin bloqueos", UI_NOTICE_ERROR, 3000);
                } else {
                    (void)ui_notify_text(TEXT_CHESS, "Movimiento no válido o no enviado", UI_NOTICE_ERROR, 3000);
                }
            }
            return true;
        }
        if (ev->key == UI_KEY_UP || ev->key == UI_KEY_DOWN ||
            ev->key == UI_KEY_LEFT || ev->key == UI_KEY_RIGHT) {
            board_cursor = (int8_t)((row * 8) + col);
            return true;
        }
    }
    if (ev->type == UI_EVENT_KEY_RELEASE && ev->key == UI_KEY_GREEN && game.state == CHESS_IDLE) {
        char name[CHESS_NAME_MAX + 1];
        snprintf(name, sizeof(name), "%lu", (unsigned long)codeplug_get_dmr_id());
        if (invite_id[0]) (void)chess_invite((uint32_t)strtoul(invite_id, NULL, 10), name);
        else if (menu_mode == CHESS_MODE_SINGLE) (void)chess_single_start(name);
        return true;
    }
    if (ev->type == UI_EVENT_KEY_RELEASE && ev->key == UI_KEY_LEFT) {
        char name[CHESS_NAME_MAX + 1];
        snprintf(name, sizeof(name), "%lu", (unsigned long)codeplug_get_dmr_id());
        if (game.state == CHESS_INVITE_RECEIVED) {
            (void)chess_accept(name);
        } else if (game.state == CHESS_IDLE && invite_id[0]) {
            (void)chess_invite((uint32_t)strtoul(invite_id, NULL, 10), name);
        } else if (game.state == CHESS_IDLE) {
            menu_mode = CHESS_MODE_ONLINE;
        }
        return true;
    }
    if (ev->type == UI_EVENT_KEY_RELEASE && ev->key == UI_KEY_RIGHT && game.state == CHESS_IDLE &&
        !invite_id[0]) {
        menu_mode = CHESS_MODE_SINGLE;
        return true;
    }
    if (ev->type == UI_EVENT_KEY_RELEASE && ev->key == UI_KEY_SK1) {
        (void)chess_cancel();
        return true;
    }
    if (ev->type == UI_EVENT_KEY_RELEASE && ev->key == UI_KEY_RED) {
        ui_pop();
        return false;
    }
    return ev->type == UI_EVENT_DATA;
}

const ui_screen_t chess_screen = {
    .enter = chess_screen_enter,
    .leave = chess_screen_leave,
    .handle = chess_screen_handle,
    .draw = chess_screen_draw,
};
