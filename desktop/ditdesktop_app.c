/* DitEditor / desktop/ditdesktop_app.c
 * Cross-platform DitDesktop host for DitEditor with real 8x12 ASCII font rendering,
 * gap-buffer-backed editable tabs, undo/redo, Kanban board, and responsive VS Code Dark+ UI.
 * Zero AppKit, zero Electron — uses DitDesktop's shared C-ABI (DDCallbacks + dd_blit_rgb24).
 *
 * Build (Linux GTK4):
 *   ./diteditor dd-app
 * Headless link/smoke verify (no GTK4 needed):
 *   clang -O2 -std=c99 -Wall -Wextra -DDIT_DD_HEADLESS_TEST \
 *     desktop/ditdesktop_app.c desktop/font8x12.c build/desktop_v2.o -o build/diteditor-dd-check
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "../../DitDesktop/include/dit_desktop_common.h"
#include "font8x12.h"
#include "dit_ai_edit.h"

/* Pure-Dit reactive pixel rasterizer exported by src/desktop_v2.dt (f20..f49) */
extern int32_t dit_f45(int32_t x, int32_t y, int32_t active_tab, int32_t active_panel);

#define DIT_WIN_W       960
#define DIT_WIN_H       560
#define DIT_MIN_W       640
#define DIT_MIN_H       400

#define DIT_MAX_TABS    3
#define DIT_GAP_CAP     16384
#define DIT_UNDO_MAX    16
#define DIT_MAX_CARDS   5
#define DIT_MOD_CTRL    0x04
#define DIT_MOD_SHIFT   0x01

/* Keysym constants (X11 / GTK / portable subset) */
#define KEY_BACKSPACE   0xFF08
#define KEY_TAB         0xFF09
#define KEY_RETURN      0xFF0D
#define KEY_ESCAPE      0xFF1B
#define KEY_HOME        0xFF50
#define KEY_LEFT        0xFF51
#define KEY_UP          0xFF52
#define KEY_RIGHT       0xFF53
#define KEY_DOWN        0xFF54
#define KEY_END         0xFF57
#define KEY_DELETE      0xFFFF
#define KEY_F1          0xFFBE
#define KEY_F2          0xFFBF
#define KEY_F3          0xFFC0
#define KEY_F4          0xFFC1
#define KEY_F5          0xFFC2

/* VS Code Dark+ Palette */
#define COL_TITLEBAR    0x323233
#define COL_PILL_BG     0x282829
#define COL_PILL_BORDER 0x454547
#define COL_ACTIVITY    0x1B1B1C
#define COL_SIDEBAR     0x252526
#define COL_SIDEBAR_ACT 0x37373D
#define COL_BORDER      0x1B1B1C
#define COL_PANEL_BDR   0x3C3C3C
#define COL_EDITOR_BG   0x1E1E1E
#define COL_TAB_INACT   0x2D2D2D
#define COL_ACTIVE_LINE 0x282828
#define COL_ACCENT      0x007ACC
#define COL_TEXT        0xD4D4D4
#define COL_TEXT_BRIGHT 0xFFFFFF
#define COL_TEXT_MUTED  0x858585
#define COL_TEXT_DIM    0x6E6E6E
#define COL_COMMENT     0x6A9955
#define COL_STRING      0xCE9178
#define COL_NUMBER      0xB5CEA8
#define COL_KEYWORD     0x569CD6
#define COL_GREEN       0x89D185
#define COL_YELLOW      0xDCDCAA
#define COL_BLUE_LIGHT  0x4FC1FF
#define COL_RED         0xF48771
#define COL_CARD_BG     0x2E2E2E
#define COL_COL_BG      0x232326
#define COL_DIFF_CUR    0x1E3A24
#define COL_DIFF_INC    0x1E354A
#define COL_BTN_BG      0x333338
#define COL_BTN_BLUE    0x0E639C
#define COL_BTN_GREEN   0x2D6A4F

typedef struct {
    char data[DIT_GAP_CAP];
    int32_t gap_start;
    int32_t gap_end;
} GapBuffer;

typedef struct {
    char text[DIT_GAP_CAP];
    int32_t len;
    int32_t cursor;
} UndoSnap;

typedef struct {
    const char *path;
    const char *label;
    GapBuffer buf;
    int32_t dirty;
    int32_t scroll_line;
    UndoSnap undo[DIT_UNDO_MAX];
    int32_t undo_count;
    int32_t undo_pos;
} EditorTab;

typedef struct {
    const char *title;
    int32_t col; /* 0=TODO, 1=IN PROGRESS, 2=DONE */
    int32_t tag_color;
} KanbanCard;

typedef struct {
    int32_t active_tab;    /* 0=demo.dt, 1=buffer.dt, 2=ai.dt */
    int32_t active_panel;  /* 0=TERMINAL, 1=DEBUG, 2=TASKS, 3=MERGE, 4=AI */
    int32_t active_act;    /* 0=Files, 1=Search, 2=Git, 3=Ext, 4=Debug */
    int32_t ai_mode;       /* 0=Ask, 1=Edit, 2=Agent */
    int32_t merge_choice;  /* 0=none, 1=current, 2=incoming, 3=both */
    int32_t scroll_y;
    int32_t last_key;
    int32_t mouse_x;
    int32_t mouse_y;
    int32_t win_w;
    int32_t win_h;
    int32_t fb_w;
    int32_t fb_h;
    int32_t explorer_collapsed;
    /* Overlay modes: 0=none, 1=find, 2=workspace_search, 3=quick_open, 4=palette, 5=goto_line, 6=inline_edit */
    int32_t overlay_mode;
    char overlay_query[64];
    int32_t overlay_sel;
    int32_t find_match_pos;
    int32_t find_match_count;
    int32_t ac_visible;
    int32_t ac_sel;
    /* Cross-platform context menu: ctx_kind 0=none, 1=editor, 2=tab, 3=explorer */
    int32_t ctx_visible;
    int32_t ctx_kind;
    int32_t ctx_x;
    int32_t ctx_y;
    int32_t ctx_sel;
    int32_t ctx_target_idx;
    char ai_diff_buf[2048];
    char ai_before_buf[DIT_CKPT_BUF];
    char ai_after_buf[DIT_CKPT_BUF];
    DitCheckpointRing ckpts;
    char term_buf[512];
    char ai_prompt_buf[512];
    char status_msg[64];
    EditorTab tabs[DIT_MAX_TABS];
    KanbanCard cards[DIT_MAX_CARDS];
    uint8_t *fb;
} DitAppState;

static DitAppState g_app;

static const char *k_sidebar_files[] = {
    "examples/demo.dt",
    "src/buffer.dt",
    "src/debug.dt",
    "src/tasks.dt",
    "src/kanban.dt",
    "src/merge.dt",
    "src/ai.dt",
    "src/lsp.dt",
};
#define SIDEBAR_FILE_COUNT 8

static const char *k_panel_names[5] = {
    "TERMINAL", "DEBUG", "TASKS", "MERGE", "AI"
};

static const char *k_fallback_demo =
    ";; examples/demo.dt - DitEditor sample\n"
    "f0 i>i + 0 #1\n"
    "f1 ii>i * 0 1\n"
    ";; Entry point\n"
    "f2 >i c1 c0 #41 #2\n"
    "let msg = \"Hello DitEditor!\"\n"
    "let count = 42\n";

static const char *k_fallback_buf =
    ";; src/buffer.dt - Gap buffer core\n"
    ";; f0: buf_len(cap, gap_len)\n"
    "f0 ii>i - 0 1\n"
    ";; f1: buf_insert_at(pos, ch)\n"
    "f1 ii>i + 0 #1\n"
    "let status = \"ready\"\n";

static const char *k_fallback_ai =
    ";; src/ai.dt - AI coding assistant\n"
    ";; Modes: Ask=0, Edit=1, Agent=2\n"
    "f0 i>i ~ = 0 #2 #100 #10\n"
    "let model = \"dit-local\"\n"
    "return 0\n";

/* --- Gap Buffer Helpers --- */

static void gb_init_from(GapBuffer *gb, const char *src, int32_t len) {
    if (len < 0) len = 0;
    if (len > DIT_GAP_CAP - 1) len = DIT_GAP_CAP - 1;
    memcpy(gb->data, src, (size_t)len);
    gb->gap_start = len;
    gb->gap_end = DIT_GAP_CAP;
}

static int32_t gb_len(const GapBuffer *gb) {
    return gb->gap_start + (DIT_GAP_CAP - gb->gap_end);
}

static char gb_at(const GapBuffer *gb, int32_t pos) {
    if (pos < gb->gap_start) return gb->data[pos];
    return gb->data[gb->gap_end + (pos - gb->gap_start)];
}

static void gb_move_cursor(GapBuffer *gb, int32_t pos) {
    int32_t total = gb_len(gb);
    if (pos < 0) pos = 0;
    if (pos > total) pos = total;
    while (gb->gap_start > pos) {
        gb->gap_start--;
        gb->gap_end--;
        gb->data[gb->gap_end] = gb->data[gb->gap_start];
    }
    while (gb->gap_start < pos) {
        gb->data[gb->gap_start] = gb->data[gb->gap_end];
        gb->gap_start++;
        gb->gap_end++;
    }
}

static int gb_insert_char(GapBuffer *gb, char ch) {
    if (gb->gap_start >= gb->gap_end) return 0;
    gb->data[gb->gap_start++] = ch;
    return 1;
}

static int gb_backspace(GapBuffer *gb) {
    if (gb->gap_start <= 0) return 0;
    gb->gap_start--;
    return 1;
}

static int gb_delete(GapBuffer *gb) {
    if (gb->gap_end >= DIT_GAP_CAP) return 0;
    gb->gap_end++;
    return 1;
}

static void gb_flatten(const GapBuffer *gb, char *out, int32_t cap) {
    int32_t total = gb_len(gb);
    if (total > cap - 1) total = cap - 1;
    int32_t p1 = gb->gap_start < total ? gb->gap_start : total;
    if (p1 > 0) memcpy(out, gb->data, (size_t)p1);
    int32_t rem = total - p1;
    if (rem > 0) memcpy(out + p1, gb->data + gb->gap_end, (size_t)rem);
    out[total] = '\0';
}

/* --- Undo/Redo Snapshots --- */

static void tab_push_undo(EditorTab *t) {
    if (!t) return;
    if (t->undo_pos < t->undo_count - 1) {
        t->undo_count = t->undo_pos + 1;
    }
    if (t->undo_count >= DIT_UNDO_MAX) {
        memmove(&t->undo[0], &t->undo[1], (size_t)(DIT_UNDO_MAX - 1) * sizeof(UndoSnap));
        t->undo_count = DIT_UNDO_MAX - 1;
    }
    UndoSnap *s = &t->undo[t->undo_count];
    gb_flatten(&t->buf, s->text, DIT_GAP_CAP);
    s->len = gb_len(&t->buf);
    s->cursor = t->buf.gap_start;
    t->undo_pos = t->undo_count;
    t->undo_count++;
}

static void tab_undo(EditorTab *t) {
    if (!t || t->undo_pos <= 0) return;
    t->undo_pos--;
    UndoSnap *s = &t->undo[t->undo_pos];
    gb_init_from(&t->buf, s->text, s->len);
    gb_move_cursor(&t->buf, s->cursor);
    t->dirty = 1;
}

static void tab_redo(EditorTab *t) {
    if (!t || t->undo_pos >= t->undo_count - 1) return;
    t->undo_pos++;
    UndoSnap *s = &t->undo[t->undo_pos];
    gb_init_from(&t->buf, s->text, s->len);
    gb_move_cursor(&t->buf, s->cursor);
    t->dirty = 1;
}

static void tab_save(EditorTab *t) {
    if (!t || !t->path) return;
    FILE *fp = fopen(t->path, "wb");
    if (!fp) {
        snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Save failed");
        return;
    }
    char tmp[DIT_GAP_CAP];
    gb_flatten(&t->buf, tmp, DIT_GAP_CAP);
    size_t n = strlen(tmp);
    if (fwrite(tmp, 1, n, fp) == n) {
        t->dirty = 0;
        snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Saved %s", t->label);
    } else {
        snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Write error");
    }
    fclose(fp);
}

static void tab_load(EditorTab *t, const char *path, const char *label, const char *fallback) {
    memset(t, 0, sizeof(*t));
    t->path = path;
    t->label = label;
    char tmp[DIT_GAP_CAP];
    size_t got = 0;
    FILE *fp = fopen(path, "rb");
    if (fp) {
        got = fread(tmp, 1, DIT_GAP_CAP - 1, fp);
        fclose(fp);
        /* Strip CR for clean LF editing */
        size_t out = 0;
        for (size_t i = 0; i < got; i++) {
            if (tmp[i] != '\r') tmp[out++] = tmp[i];
        }
        got = out;
    }
    if (got > 0) {
        tmp[got] = '\0';
        gb_init_from(&t->buf, tmp, (int32_t)got);
    } else {
        gb_init_from(&t->buf, fallback, (int32_t)strlen(fallback));
    }
    gb_move_cursor(&t->buf, 0);
    t->undo_count = 0;
    t->undo_pos = -1;
    tab_push_undo(t);
}

static void compute_cursor_line_col(const GapBuffer *gb, int32_t *out_line, int32_t *out_col) {
    int32_t line = 0, col = 0;
    for (int32_t i = 0; i < gb->gap_start; i++) {
        if (gb->data[i] == '\n') {
            line++;
            col = 0;
        } else {
            col++;
        }
    }
    *out_line = line;
    *out_col = col;
}

static void move_cursor_vertical(GapBuffer *gb, int32_t delta) {
    int32_t cur_line = 0, cur_col = 0;
    compute_cursor_line_col(gb, &cur_line, &cur_col);
    int32_t target_line = cur_line + delta;
    if (target_line < 0) target_line = 0;

    int32_t total = gb_len(gb);
    int32_t line = 0, pos = 0;
    while (pos < total && line < target_line) {
        if (gb_at(gb, pos) == '\n') line++;
        pos++;
    }
    int32_t col = 0;
    while (pos < total && col < cur_col && gb_at(gb, pos) != '\n') {
        pos++;
        col++;
    }
    gb_move_cursor(gb, pos);
}

static void move_cursor_line_edge(GapBuffer *gb, int to_end) {
    int32_t total = gb_len(gb);
    int32_t pos = gb->gap_start;
    if (!to_end) {
        while (pos > 0 && gb_at(gb, pos - 1) != '\n') pos--;
    } else {
        while (pos < total && gb_at(gb, pos) != '\n') pos++;
    }
    gb_move_cursor(gb, pos);
}

/* --- Drawing Helpers --- */

static void draw_circle(uint8_t *fb, int32_t fbw, int32_t fbh,
                        int32_t cx, int32_t cy, int32_t r, int32_t rgb) {
    int32_t rsq = r * r;
    for (int32_t dy = -r; dy <= r; dy++) {
        for (int32_t dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= rsq) {
                dit_fb_fill_rect(fb, fbw, fbh, cx + dx, cy + dy, 1, 1, rgb);
            }
        }
    }
}

static void draw_activity_icons(uint8_t *fb, int32_t w, int32_t h, int32_t active_act) {
    /* 0: Files */
    int32_t c0 = (active_act == 0) ? COL_TEXT_BRIGHT : COL_TEXT_MUTED;
    dit_fb_draw_border(fb, w, h, 14, 42, 14, 18, c0);
    dit_fb_fill_rect(fb, w, h, 17, 47, 8, 1, c0);
    dit_fb_fill_rect(fb, w, h, 17, 51, 8, 1, c0);
    dit_fb_fill_rect(fb, w, h, 17, 55, 5, 1, c0);

    /* 1: Search */
    int32_t c1 = (active_act == 1) ? COL_TEXT_BRIGHT : COL_TEXT_MUTED;
    draw_circle(fb, w, h, 20, 99, 6, c1);
    draw_circle(fb, w, h, 20, 99, 4, COL_ACTIVITY);
    for (int32_t i = 0; i < 6; i++) {
        dit_fb_fill_rect(fb, w, h, 24 + i, 103 + i, 2, 2, c1);
    }

    /* 2: Git */
    int32_t c2 = (active_act == 2) ? COL_TEXT_BRIGHT : COL_TEXT_MUTED;
    draw_circle(fb, w, h, 16, 144, 3, c2);
    draw_circle(fb, w, h, 27, 150, 3, c2);
    draw_circle(fb, w, h, 16, 160, 3, c2);
    dit_fb_fill_rect(fb, w, h, 15, 147, 2, 11, c2);
    dit_fb_fill_rect(fb, w, h, 17, 150, 8, 2, c2);

    /* 3: Extensions */
    int32_t c3 = (active_act == 3) ? COL_TEXT_BRIGHT : COL_TEXT_MUTED;
    dit_fb_draw_border(fb, w, h, 14, 190, 7, 7, c3);
    dit_fb_draw_border(fb, w, h, 23, 190, 7, 7, c3);
    dit_fb_draw_border(fb, w, h, 14, 199, 7, 7, c3);
    dit_fb_draw_border(fb, w, h, 23, 199, 7, 7, c3);

    /* 4: Debug */
    int32_t c4 = (active_act == 4) ? COL_TEXT_BRIGHT : COL_TEXT_MUTED;
    draw_circle(fb, w, h, 22, 244, 6, c4);
    draw_circle(fb, w, h, 22, 244, 4, COL_ACTIVITY);
    dit_fb_fill_rect(fb, w, h, 20, 240, 4, 8, c4);
    dit_fb_fill_rect(fb, w, h, 13, 241, 3, 1, c4);
    dit_fb_fill_rect(fb, w, h, 28, 241, 3, 1, c4);
    dit_fb_fill_rect(fb, w, h, 13, 247, 3, 1, c4);
    dit_fb_fill_rect(fb, w, h, 28, 247, 3, 1, c4);
}

static int is_keyword(const char *s, int32_t len) {
    if (len == 2 && s[0] == 'f' && isdigit((unsigned char)s[1])) return 1;
    if (len == 3 && s[0] == 'f' && isdigit((unsigned char)s[1]) && isdigit((unsigned char)s[2])) return 1;
    if (len == 2 && s[0] == 'c' && isdigit((unsigned char)s[1])) return 1;
    if (len == 3 && s[0] == 'c' && isdigit((unsigned char)s[1]) && isdigit((unsigned char)s[2])) return 1;
    if (len == 3 && strncmp(s, "let", 3) == 0) return 1;
    if (len == 2 && strncmp(s, "fn", 2) == 0) return 1;
    if (len == 2 && strncmp(s, "if", 2) == 0) return 1;
    if (len == 4 && strncmp(s, "else", 4) == 0) return 1;
    if (len == 6 && strncmp(s, "return", 6) == 0) return 1;
    if (len == 1 && (s[0] == 'u' || s[0] == 'S' || s[0] == 'L')) return 1;
    return 0;
}

static void draw_code_line(uint8_t *fb, int32_t w, int32_t h,
                           int32_t x, int32_t y, const char *line, int32_t len, int32_t max_chars) {
    if (len <= 0 || max_chars <= 0) return;

    /* Check leading comment (;;) or (//) */
    int32_t lead = 0;
    while (lead < len && (line[lead] == ' ' || line[lead] == '\t')) lead++;
    if (lead < len && (line[lead] == ';' || (lead + 1 < len && line[lead] == '/' && line[lead + 1] == '/'))) {
        int32_t n = len < max_chars ? len : max_chars;
        dit_fb_draw_text_max(fb, w, h, x, y, line, n, COL_COMMENT);
        return;
    }

    int32_t i = 0;
    int32_t col = 0;
    while (i < len && col < max_chars) {
        char ch = line[i];
        int32_t px = x + col * DIT_FONT_W;

        if (ch == '\t') {
            col += 4;
            i++;
            continue;
        }
        if (ch == '"') {
            dit_fb_draw_char(fb, w, h, px, y, ch, COL_STRING);
            i++; col++;
            while (i < len && col < max_chars) {
                dit_fb_draw_char(fb, w, h, x + col * DIT_FONT_W, y, line[i], COL_STRING);
                char sc = line[i];
                i++; col++;
                if (sc == '"') break;
            }
            continue;
        }
        if (ch == ';' && i + 1 < len && line[i + 1] == ';') {
            int32_t rem = len - i;
            if (rem > max_chars - col) rem = max_chars - col;
            dit_fb_draw_text_max(fb, w, h, px, y, line + i, rem, COL_COMMENT);
            break;
        }
        if (ch == '#' || isdigit((unsigned char)ch)) {
            int32_t start = i;
            if (ch == '#') i++;
            while (i < len && isdigit((unsigned char)line[i])) i++;
            if (i == start + 1 && ch == '#') {
                dit_fb_draw_char(fb, w, h, px, y, ch, COL_NUMBER);
                col++;
            } else {
                for (int32_t k = start; k < i && col < max_chars; k++, col++) {
                    dit_fb_draw_char(fb, w, h, x + col * DIT_FONT_W, y, line[k], COL_NUMBER);
                }
            }
            continue;
        }
        if (isalpha((unsigned char)ch) || ch == '_') {
            int32_t start = i;
            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '_')) i++;
            int32_t tlen = i - start;
            int32_t color = is_keyword(line + start, tlen) ? COL_KEYWORD : COL_TEXT;
            for (int32_t k = start; k < i && col < max_chars; k++, col++) {
                dit_fb_draw_char(fb, w, h, x + col * DIT_FONT_W, y, line[k], color);
            }
            continue;
        }
        dit_fb_draw_char(fb, w, h, px, y, ch, COL_TEXT);
        i++;
        col++;
    }
}

static void render_frame(int32_t req_w, int32_t req_h) {
    int32_t w = (req_w >= DIT_MIN_W) ? req_w : DIT_WIN_W;
    int32_t h = (req_h >= DIT_MIN_H) ? req_h : DIT_WIN_H;
    g_app.win_w = w;
    g_app.win_h = h;

    if (!g_app.fb || g_app.fb_w != w || g_app.fb_h != h) {
        uint8_t *nfb = (uint8_t *)realloc(g_app.fb, (size_t)w * (size_t)h * 3);
        if (!nfb) return;
        g_app.fb = nfb;
        g_app.fb_w = w;
        g_app.fb_h = h;
    }

    uint8_t *fb = g_app.fb;
    int32_t act_w = 44;
    int32_t side_w = 180;
    int32_t main_x = act_w + side_w; /* 224 */
    int32_t title_h = 28;
    int32_t tab_h = 34;              /* y=28..62 */
    int32_t crumb_h = 24;            /* y=62..86 */
    int32_t status_h = 25;           /* bottom 25px */
    int32_t status_y = h - status_h; /* 535 at h=560 */
    int32_t panel_h = (h >= 500) ? 141 : (h / 3);
    int32_t panel_y = status_y - panel_h; /* 394 at h=560 */
    int32_t editor_y = title_h + tab_h + crumb_h; /* 86 */
    int32_t editor_h = panel_y - editor_y;
    int32_t gutter_w = 56;
    int32_t minimap_w = 72;
    int32_t code_x = main_x + gutter_w + 8;
    int32_t code_w = w - code_x - minimap_w - 8;
    if (code_w < 80) code_w = 80;

    EditorTab *tab = &g_app.tabs[g_app.active_tab];
    int32_t cur_line = 0, cur_col = 0;
    compute_cursor_line_col(&tab->buf, &cur_line, &cur_col);

    /* 1. Title bar (pixel 0,0 MUST be #323233) */
    dit_fb_fill_rect(fb, w, h, 0, 0, w, title_h, COL_TITLEBAR);
    draw_circle(fb, w, h, 18, 14, 6, 0xFF5F56);
    draw_circle(fb, w, h, 38, 14, 6, 0xFFBD2E);
    draw_circle(fb, w, h, 58, 14, 6, 0x27C93F);

    char title_buf[96];
    snprintf(title_buf, sizeof(title_buf), "DitEditor - %s%s", tab->path, tab->dirty ? " *" : "");
    int32_t pill_w = 300;
    int32_t pill_x = (w - pill_w) / 2;
    dit_fb_fill_rect(fb, w, h, pill_x, 4, pill_w, 20, COL_PILL_BG);
    dit_fb_draw_border(fb, w, h, pill_x, 4, pill_w, 20, COL_PILL_BORDER);
    int32_t tlen = (int32_t)strlen(title_buf);
    int32_t tx = pill_x + (pill_w - tlen * DIT_FONT_W) / 2;
    if (tx < pill_x + 6) tx = pill_x + 6;
    dit_fb_draw_text_max(fb, w, h, tx, 8, title_buf, (pill_w - 12) / DIT_FONT_W, COL_TEXT);

    /* 2. Activity bar */
    dit_fb_fill_rect(fb, w, h, 0, title_h, act_w, status_y - title_h, COL_ACTIVITY);
    dit_fb_fill_rect(fb, w, h, act_w - 1, title_h, 1, status_y - title_h, 0x28282A);
    int32_t ay = 36 + g_app.active_act * 48;
    dit_fb_fill_rect(fb, w, h, 0, ay, 3, 32, COL_ACCENT);
    draw_activity_icons(fb, w, h, g_app.active_act);

    /* 3. Explorer sidebar */
    dit_fb_fill_rect(fb, w, h, act_w, title_h, side_w, status_y - title_h, COL_SIDEBAR);
    dit_fb_fill_rect(fb, w, h, main_x - 1, title_h, 1, status_y - title_h, COL_BORDER);
    dit_fb_draw_text(fb, w, h, act_w + 14, title_h + 10, "EXPLORER", COL_TEXT_MUTED);
    dit_fb_draw_text(fb, w, h, act_w + 12, title_h + 30,
                     g_app.explorer_collapsed ? "> DIT-EDITOR" : "v DIT-EDITOR", COL_TEXT);

    if (!g_app.explorer_collapsed) {
        for (int32_t i = 0; i < SIDEBAR_FILE_COUNT; i++) {
            int32_t ry = title_h + 52 + i * 24;
            if (ry + 20 > status_y) break;
            int32_t is_sel = (strcmp(k_sidebar_files[i], tab->path) == 0);
            if (is_sel) {
                dit_fb_fill_rect(fb, w, h, act_w, ry, side_w - 1, 22, COL_SIDEBAR_ACT);
            }
            int32_t badge_col = dd_file_badge_hex(k_sidebar_files[i]);
            dit_fb_fill_rect(fb, w, h, act_w + 14, ry + 7, 8, 8, badge_col);
            dit_fb_draw_text_max(fb, w, h, act_w + 28, ry + 5,
                                 k_sidebar_files[i], 19,
                                 is_sel ? COL_TEXT_BRIGHT : COL_TEXT);
        }
    }

    /* 4. Tab bar */
    dit_fb_fill_rect(fb, w, h, main_x, title_h, w - main_x, tab_h, COL_TAB_INACT);
    dit_fb_fill_rect(fb, w, h, main_x, title_h + tab_h - 1, w - main_x, 1, COL_BORDER);
    int32_t tab_xs[3] = { main_x, main_x + 130, main_x + 244 };
    int32_t tab_ws[3] = { 130, 114, 98 };
    for (int32_t i = 0; i < DIT_MAX_TABS; i++) {
        int32_t is_act = (i == g_app.active_tab);
        dit_fb_fill_rect(fb, w, h, tab_xs[i], title_h, tab_ws[i], tab_h - 1,
                         is_act ? COL_EDITOR_BG : COL_TAB_INACT);
        if (is_act) {
            dit_fb_fill_rect(fb, w, h, tab_xs[i], title_h, tab_ws[i], 2, COL_ACCENT);
        }
        dit_fb_fill_rect(fb, w, h, tab_xs[i] + tab_ws[i] - 1, title_h, 1, tab_h, COL_BORDER);
        dit_fb_fill_rect(fb, w, h, tab_xs[i] + 10, title_h + 13, 8, 8, COL_BLUE_LIGHT);
        char lbl[32];
        snprintf(lbl, sizeof(lbl), "%s%s", g_app.tabs[i].label, g_app.tabs[i].dirty ? "*" : "");
        dit_fb_draw_text_max(fb, w, h, tab_xs[i] + 24, title_h + 11, lbl,
                             (tab_ws[i] - 30) / DIT_FONT_W,
                             is_act ? COL_TEXT_BRIGHT : COL_TEXT_MUTED);
    }
    /* '+' button */
    dit_fb_draw_char(fb, w, h, main_x + 354, title_h + 11, '+', COL_TEXT);

    /* 5. Breadcrumb */
    dit_fb_fill_rect(fb, w, h, main_x, title_h + tab_h, w - main_x, crumb_h, COL_EDITOR_BG);
    dit_fb_fill_rect(fb, w, h, main_x, editor_y - 1, w - main_x, 1, 0x2A2A2D);
    char crumb[128];
    snprintf(crumb, sizeof(crumb), "workspace > %s", tab->path);
    dit_fb_draw_text_max(fb, w, h, main_x + 16, title_h + tab_h + 6, crumb,
                         (w - main_x - 32) / DIT_FONT_W, COL_TEXT_MUTED);

    /* 6. Editor area */
    dit_fb_fill_rect(fb, w, h, main_x, editor_y, w - main_x, editor_h, COL_EDITOR_BG);
    dit_fb_fill_rect(fb, w, h, w - minimap_w, editor_y, 1, editor_h, 0x252526);

    int32_t line_h = 20;
    int32_t vis_lines = editor_h / line_h;
    if (cur_line < tab->scroll_line) tab->scroll_line = cur_line;
    if (cur_line >= tab->scroll_line + vis_lines) tab->scroll_line = cur_line - vis_lines + 1;

    char flat[DIT_GAP_CAP];
    gb_flatten(&tab->buf, flat, DIT_GAP_CAP);
    int32_t total_len = (int32_t)strlen(flat);

    int32_t line_idx = 0;
    int32_t pos = 0;
    int32_t max_code_chars = code_w / DIT_FONT_W;
    if (max_code_chars < 10) max_code_chars = 10;

    while (pos <= total_len) {
        int32_t end = pos;
        while (end < total_len && flat[end] != '\n') end++;
        int32_t llen = end - pos;

        /* Minimap bar */
        int32_t my = editor_y + 4 + (line_idx - tab->scroll_line) * 4;
        if (my >= editor_y && my < panel_y - 2 && llen > 0) {
            int32_t mw = llen * 2;
            if (mw > minimap_w - 14) mw = minimap_w - 14;
            int32_t mc = (flat[pos] == ';') ? COL_COMMENT : 0x569CD6;
            dit_fb_fill_rect(fb, w, h, w - minimap_w + 8, my, mw, 2, mc);
        }

        if (line_idx >= tab->scroll_line && line_idx < tab->scroll_line + vis_lines) {
            int32_t ry = editor_y + (line_idx - tab->scroll_line) * line_h;
            if (line_idx == cur_line) {
                dit_fb_fill_rect(fb, w, h, main_x, ry, w - main_x - minimap_w, line_h, COL_ACTIVE_LINE);
            }

            /* Line number */
            char lnum[16];
            snprintf(lnum, sizeof(lnum), "%3d", line_idx + 1);
            dit_fb_draw_text(fb, w, h, main_x + 14, ry + 4, lnum,
                             (line_idx == cur_line) ? COL_TEXT_BRIGHT : COL_TEXT_DIM);

            /* Git diff marker */
            if (line_idx == 1 || line_idx == 2) {
                dit_fb_fill_rect(fb, w, h, main_x + gutter_w - 3, ry, 2, line_h, COL_GREEN);
            } else if (line_idx == 5 && tab->dirty) {
                dit_fb_fill_rect(fb, w, h, main_x + gutter_w - 3, ry, 2, line_h, COL_BLUE_LIGHT);
            }

            /* Real syntax-colored code text */
            draw_code_line(fb, w, h, code_x, ry + 4, flat + pos, llen, max_code_chars);

            /* Cursor bar */
            if (line_idx == cur_line) {
                int32_t cx = code_x + cur_col * DIT_FONT_W;
                if (cx < w - minimap_w - 4) {
                    dit_fb_fill_rect(fb, w, h, cx, ry + 2, 2, line_h - 4, 0x528BFF);
                }
            }
        }

        if (end >= total_len) break;
        pos = end + 1;
        line_idx++;
    }

    /* 7. Bottom panel */
    dit_fb_fill_rect(fb, w, h, main_x, panel_y, w - main_x, panel_h, COL_EDITOR_BG);
    dit_fb_fill_rect(fb, w, h, main_x, panel_y, w - main_x, 1, COL_PANEL_BDR);

    int32_t ptab_xs[5] = { main_x + 16, main_x + 100, main_x + 164, main_x + 228, main_x + 292 };
    int32_t ptab_ws[5] = { 68, 48, 48, 48, 32 };
    for (int32_t i = 0; i < 5; i++) {
        int32_t is_act = (i == g_app.active_panel);
        dit_fb_draw_text(fb, w, h, ptab_xs[i], panel_y + 10, k_panel_names[i],
                         is_act ? COL_TEXT_BRIGHT : COL_TEXT_MUTED);
        if (is_act) {
            dit_fb_fill_rect(fb, w, h, ptab_xs[i], panel_y + 27, ptab_ws[i], 2, COL_ACCENT);
        }
    }

    /* Panel body */
    int32_t body_y = panel_y + 34;
    if (g_app.active_panel == 0) {
        /* TERMINAL */
        int32_t af_w = 82, af_h = 22;
        int32_t af_x = w - af_w - 18;
        int32_t af_y = body_y + 4;
        dit_fb_fill_rect(fb, w, h, af_x, af_y, af_w, af_h, COL_BTN_BLUE);
        dit_fb_draw_border(fb, w, h, af_x, af_y, af_w, af_h, COL_ACCENT);
        dit_fb_draw_text(fb, w, h, af_x + 9, af_y + 5, "Auto-Fix", COL_TEXT_BRIGHT);

        dit_fb_draw_text(fb, w, h, main_x + 16, body_y + 8, "$ ./diteditor check", COL_GREEN);
        const char *tp = g_app.term_buf;
        int32_t ty = body_y + 30;
        int32_t t_max_chars = (w - main_x - 36) / DIT_FONT_W;
        if (t_max_chars < 10) t_max_chars = 10;
        while (*tp && ty + 18 <= body_y + 74) {
            const char *nl = strchr(tp, '\n');
            int32_t llen = nl ? (int32_t)(nl - tp) : (int32_t)strlen(tp);
            if (llen > 0) {
                int32_t is_err = (strstr(tp, "error") != NULL && (!nl || strstr(tp, "error") < nl)) ||
                                 (strstr(tp, "FAIL") != NULL && (!nl || strstr(tp, "FAIL") < nl)) ||
                                 (strstr(tp, "fatal") != NULL && (!nl || strstr(tp, "fatal") < nl));
                dit_fb_draw_text_max(fb, w, h, main_x + 16, ty, tp,
                                     llen < t_max_chars ? llen : t_max_chars,
                                     is_err ? COL_RED : COL_TEXT);
                ty += 20;
            }
            if (!nl) break;
            tp = nl + 1;
        }
        dit_fb_fill_rect(fb, w, h, main_x + 14, body_y + 78, w - main_x - 32, 22, COL_ACTIVE_LINE);
        dit_fb_draw_text(fb, w, h, main_x + 20, body_y + 83, "> _", COL_TEXT_BRIGHT);
    } else if (g_app.active_panel == 1) {
        /* DEBUG */
        const char *btns[4] = { "Continue", "Step Over", "Step In", "Stop" };
        int32_t bcols[4] = { 0x3C2324, 0x2A3544, 0x243B2B, 0x333336 };
        int32_t bx = main_x + 16;
        for (int32_t i = 0; i < 4; i++) {
            int32_t bw = (int32_t)strlen(btns[i]) * DIT_FONT_W + 18;
            dit_fb_fill_rect(fb, w, h, bx, body_y + 4, bw, 22, bcols[i]);
            dit_fb_draw_border(fb, w, h, bx, body_y + 4, bw, 22, COL_PANEL_BDR);
            dit_fb_draw_text(fb, w, h, bx + 9, body_y + 9, btns[i], COL_TEXT_BRIGHT);
            bx += bw + 10;
        }
        draw_circle(fb, w, h, main_x + 22, body_y + 45, 4, COL_RED);
        dit_fb_draw_text(fb, w, h, main_x + 34, body_y + 40, "src/buffer.dt:3   buf_len()", COL_TEXT);
        draw_circle(fb, w, h, main_x + 22, body_y + 67, 4, COL_RED);
        dit_fb_draw_text(fb, w, h, main_x + 34, body_y + 62, "examples/demo.dt:5  entry()", COL_TEXT_MUTED);
    } else if (g_app.active_panel == 2) {
        /* TASKS: 3-column Kanban board */
        const char *col_titles[3] = { "TODO", "IN PROGRESS", "DONE" };
        int32_t col_accents[3] = { COL_BLUE_LIGHT, COL_YELLOW, COL_GREEN };
        int32_t col_gap = 14;
        int32_t col_w = (w - main_x - 32 - col_gap * 2) / 3;
        if (col_w < 120) col_w = 120;
        int32_t col_top = body_y + 4;
        int32_t col_h = status_y - col_top - 8;

        for (int32_t c = 0; c < 3; c++) {
            int32_t cx = main_x + 16 + c * (col_w + col_gap);
            dit_fb_fill_rect(fb, w, h, cx, col_top, col_w, col_h, COL_COL_BG);
            dit_fb_fill_rect(fb, w, h, cx, col_top, col_w, 3, col_accents[c]);
            dit_fb_draw_text(fb, w, h, cx + 10, col_top + 9, col_titles[c], col_accents[c]);

            int32_t cy = col_top + 30;
            for (int32_t k = 0; k < DIT_MAX_CARDS; k++) {
                if (g_app.cards[k].col != c) continue;
                if (cy + 24 > col_top + col_h) break;
                dit_fb_fill_rect(fb, w, h, cx + 8, cy, col_w - 16, 24, COL_CARD_BG);
                dit_fb_fill_rect(fb, w, h, cx + 8, cy, 3, 24, g_app.cards[k].tag_color);
                dit_fb_draw_text_max(fb, w, h, cx + 16, cy + 6,
                                     g_app.cards[k].title, (col_w - 28) / DIT_FONT_W, COL_TEXT);
                cy += 30;
            }
        }
    } else if (g_app.active_panel == 3) {
        /* MERGE: 3-way merge panel */
        const char *mbtns[3] = { "Accept Current", "Accept Incoming", "Accept Both" };
        int32_t mcols[3] = { 0x1E3A24, 0x1E354A, 0x3A3420 };
        int32_t mx = main_x + 16;
        for (int32_t i = 0; i < 3; i++) {
            int32_t bw = (int32_t)strlen(mbtns[i]) * DIT_FONT_W + 18;
            dit_fb_fill_rect(fb, w, h, mx, body_y + 4, bw, 22, mcols[i]);
            dit_fb_draw_border(fb, w, h, mx, body_y + 4, bw, 22,
                               (g_app.merge_choice == i + 1) ? COL_TEXT_BRIGHT : COL_PANEL_BDR);
            dit_fb_draw_text(fb, w, h, mx + 9, body_y + 9, mbtns[i], COL_TEXT_BRIGHT);
            mx += bw + 10;
        }
        /* Current band (covers y=464..494, distinct at pixel 260,475) */
        dit_fb_fill_rect(fb, w, h, main_x + 16, body_y + 36, w - main_x - 36, 28, COL_DIFF_CUR);
        dit_fb_fill_rect(fb, w, h, main_x + 16, body_y + 36, 4, 28, COL_GREEN);
        dit_fb_draw_text(fb, w, h, main_x + 28, body_y + 44, "CURRENT:  f2 >i c1 c0 #41 #2", COL_GREEN);

        /* Incoming band */
        dit_fb_fill_rect(fb, w, h, main_x + 16, body_y + 70, w - main_x - 36, 28, COL_DIFF_INC);
        dit_fb_fill_rect(fb, w, h, main_x + 16, body_y + 70, 4, 28, COL_BLUE_LIGHT);
        dit_fb_draw_text(fb, w, h, main_x + 28, body_y + 78, "INCOMING: f2 >i c1 c0 #42 #2", COL_BLUE_LIGHT);
    } else {
        /* AI */
        const char *modes[3] = { "Ask", "Edit", "Agent" };
        int32_t ax = main_x + 16;
        for (int32_t i = 0; i < 3; i++) {
            int32_t bw = 56;
            dit_fb_fill_rect(fb, w, h, ax, body_y + 4, bw, 22,
                             (g_app.ai_mode == i) ? COL_BTN_BLUE : COL_BTN_BG);
            dit_fb_draw_text(fb, w, h, ax + 12, body_y + 9, modes[i], COL_TEXT_BRIGHT);
            ax += bw + 8;
        }
        ax += 16;
        dit_fb_fill_rect(fb, w, h, ax, body_y + 4, 82, 22, COL_BTN_GREEN);
        dit_fb_draw_text(fb, w, h, ax + 9, body_y + 9, "Generate", COL_TEXT_BRIGHT);
        ax += 90;
        dit_fb_fill_rect(fb, w, h, ax, body_y + 4, 62, 22, COL_BTN_BG);
        dit_fb_draw_text(fb, w, h, ax + 11, body_y + 9, "Apply", COL_TEXT_BRIGHT);
        ax += 70;
        dit_fb_fill_rect(fb, w, h, ax, body_y + 4, 86, 22, COL_BTN_BG);
        dit_fb_draw_border(fb, w, h, ax, body_y + 4, 86, 22, COL_PANEL_BDR);
        dit_fb_draw_text(fb, w, h, ax + 7, body_y + 9, "Save Ckpt", COL_TEXT_BRIGHT);
        ax += 94;
        dit_fb_fill_rect(fb, w, h, ax, body_y + 4, 80, 22, 0x3C2324);
        dit_fb_draw_border(fb, w, h, ax, body_y + 4, 80, 22, COL_RED);
        dit_fb_draw_text(fb, w, h, ax + 8, body_y + 9, "Rollback", COL_TEXT_BRIGHT);

        char ckpt_lbl[48];
        snprintf(ckpt_lbl, sizeof(ckpt_lbl), "Checkpoints: %d", g_app.ckpts.count);
        dit_fb_draw_text(fb, w, h, ax + 90, body_y + 9, ckpt_lbl, COL_TEXT_MUTED);

        if (g_app.ai_prompt_buf[0] != '\0') {
            const char *pp = g_app.ai_prompt_buf;
            int32_t py = body_y + 38;
            int32_t p_max_chars = (w - main_x - 36) / DIT_FONT_W;
            if (p_max_chars < 10) p_max_chars = 10;
            int32_t line_no = 0;
            while (*pp && py + 16 <= status_y - 4 && line_no < 3) {
                const char *nl = strchr(pp, '\n');
                int32_t llen = nl ? (int32_t)(nl - pp) : (int32_t)strlen(pp);
                if (llen > 0) {
                    dit_fb_draw_text_max(fb, w, h, main_x + 16, py, pp,
                                         llen < p_max_chars ? llen : p_max_chars,
                                         (line_no == 0) ? COL_YELLOW : COL_TEXT);
                    py += 20;
                    line_no++;
                }
                if (!nl) break;
                pp = nl + 1;
            }
        } else {
            dit_fb_draw_text(fb, w, h, main_x + 16, body_y + 42,
                             "Ghost preview: optimize gap buffer memmove on undo", 0xC586C0);
            dit_fb_draw_text(fb, w, h, main_x + 16, body_y + 66,
                             "Ready - press Ctrl+K for Inline Edit or Ctrl+1..5 for panels", COL_TEXT_MUTED);
        }
    }

    /* 8. Status bar */
    dit_fb_fill_rect(fb, w, h, 0, status_y, w, status_h, COL_ACCENT);
    char left_st[128];
    if (g_app.status_msg[0]) {
        snprintf(left_st, sizeof(left_st), "main  |  0 errors  |  %s", g_app.status_msg);
    } else {
        snprintf(left_st, sizeof(left_st), "main  |  0 errors  |  Trusted");
    }
    dit_fb_draw_text(fb, w, h, 14, status_y + 7, left_st, COL_TEXT_BRIGHT);

    char right_st[128];
    snprintf(right_st, sizeof(right_st), "Ln %d, Col %d  |  UTF-8  LF  Pure Dit", cur_line + 1, cur_col + 1);
    int32_t rlen = (int32_t)strlen(right_st);
    dit_fb_draw_text(fb, w, h, w - rlen * DIT_FONT_W - 14, status_y + 7, right_st, COL_TEXT_BRIGHT);
}

/* --- Interactive IDE Overlays: Find, Workspace Search, Quick Open, Palette, Go to Line, Autocomplete --- */
static const char *k_ac_items[] = {
    "f0 >v@i",
    "f10 i>i + 0 #1",
    "buf_new",
    "tabs_open",
    "dbg_add_bp",
    "kb_advance",
    "lsp_set_state",
    "u src/buffer.dt"
};
#define AC_ITEM_COUNT 8

static const char *k_palette_items[] = {
    "File: Save (Ctrl+S)",
    "View: Toggle Explorer",
    "Edit: Toggle Comment (Ctrl+/)",
    "Edit: Find in File (Ctrl+F)",
    "Search: Workspace (Ctrl+Shift+F)",
    "Go: Go to Line (Ctrl+G)",
    "View: Panel TERMINAL",
    "View: Panel DEBUG",
    "View: Panel TASKS (Kanban)",
    "View: Panel MERGE",
    "View: Panel AI"
};
#define PALETTE_ITEM_COUNT 11

static char to_lower_ascii(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static int str_contains_ci(const char *hay, const char *needle) {
    if (!needle || !needle[0]) return 1;
    if (!hay) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] && to_lower_ascii(p[i]) == to_lower_ascii(needle[i])) i++;
        if (i == nlen) return 1;
    }
    return 0;
}

static void run_find_in_tab(EditorTab *tab, const char *query, int32_t advance) {
    g_app.find_match_count = 0;
    if (!query || !query[0]) return;
    int32_t len = gb_len(&tab->buf);
    int32_t qlen = (int32_t)strlen(query);
    if (qlen > len) return;
    int32_t start = advance ? (tab->buf.gap_start + 1) : 0;
    int32_t first_hit = -1;
    int32_t next_hit = -1;
    for (int32_t pos = 0; pos <= len - qlen; pos++) {
        int match = 1;
        for (int32_t j = 0; j < qlen; j++) {
            if (to_lower_ascii(gb_at(&tab->buf, pos + j)) != to_lower_ascii(query[j])) {
                match = 0;
                break;
            }
        }
        if (match) {
            g_app.find_match_count++;
            if (first_hit < 0) first_hit = pos;
            if (next_hit < 0 && pos >= start) next_hit = pos;
        }
    }
    int32_t target = (next_hit >= 0) ? next_hit : first_hit;
    if (target >= 0) {
        g_app.find_match_pos = target;
        gb_move_cursor(&tab->buf, target);
    }
}

static void jump_to_line_num(EditorTab *tab, int32_t target_line) {
    if (target_line < 1) target_line = 1;
    int32_t len = gb_len(&tab->buf);
    int32_t line = 1;
    int32_t pos = 0;
    while (pos < len && line < target_line) {
        if (gb_at(&tab->buf, pos) == '\n') line++;
        pos++;
    }
    gb_move_cursor(&tab->buf, pos);
    snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Ln %d", line);
}

static void toggle_line_comment(EditorTab *tab) {
    move_cursor_line_edge(&tab->buf, 0);
    int32_t len = gb_len(&tab->buf);
    int32_t pos = tab->buf.gap_start;
    if (pos + 1 < len && gb_at(&tab->buf, pos) == ';' && gb_at(&tab->buf, pos + 1) == ';') {
        gb_delete(&tab->buf);
        gb_delete(&tab->buf);
        if (pos < gb_len(&tab->buf) && gb_at(&tab->buf, pos) == ' ') gb_delete(&tab->buf);
    } else {
        gb_insert_char(&tab->buf, ';');
        gb_insert_char(&tab->buf, ';');
        gb_insert_char(&tab->buf, ' ');
    }
    tab->dirty = 1;
    tab_push_undo(tab);
}

static void accept_autocomplete(EditorTab *tab) {
    if (g_app.ac_sel < 0 || g_app.ac_sel >= AC_ITEM_COUNT) g_app.ac_sel = 0;
    const char *text = k_ac_items[g_app.ac_sel];
    for (const char *p = text; *p; p++) gb_insert_char(&tab->buf, *p);
    tab->dirty = 1;
    tab_push_undo(tab);
    g_app.ac_visible = 0;
    snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Inserted %s", text);
}

static void execute_palette_cmd(EditorTab *tab, int32_t idx) {
    g_app.overlay_mode = 0;
    switch (idx) {
        case 0: tab_save(tab); break;
        case 1: g_app.explorer_collapsed = !g_app.explorer_collapsed; break;
        case 2: toggle_line_comment(tab); break;
        case 3: g_app.overlay_mode = 1; g_app.overlay_query[0] = '\0'; break;
        case 4: g_app.overlay_mode = 2; g_app.overlay_query[0] = '\0'; break;
        case 5: g_app.overlay_mode = 5; g_app.overlay_query[0] = '\0'; break;
        case 6: g_app.active_panel = 0; break;
        case 7: g_app.active_panel = 1; break;
        case 8: g_app.active_panel = 2; break;
        case 9: g_app.active_panel = 3; break;
        case 10: g_app.active_panel = 4; break;
        default: break;
    }
}

static void update_inline_edit_preview(EditorTab *tab) {
    gb_flatten(&tab->buf, g_app.ai_before_buf, DIT_CKPT_BUF);

    /* Heuristic offline preview: trim trailing spaces on each line */
    char trimmed[DIT_CKPT_BUF];
    int32_t out = 0;
    const char *p = g_app.ai_before_buf;
    while (*p && out < DIT_CKPT_BUF - 1) {
        const char *nl = strchr(p, '\n');
        int32_t llen = nl ? (int32_t)(nl - p) : (int32_t)strlen(p);
        while (llen > 0 && (p[llen - 1] == ' ' || p[llen - 1] == '\t')) llen--;
        int32_t avail = (DIT_CKPT_BUF - 1) - out;
        if (llen > avail) llen = avail;
        if (llen > 0) {
            memcpy(trimmed + out, p, (size_t)llen);
            out += llen;
        }
        if (nl && out < DIT_CKPT_BUF - 1) {
            trimmed[out++] = '\n';
            p = nl + 1;
        } else {
            break;
        }
    }
    trimmed[out] = '\0';

    /* Apply instruction comment/TODO stub when instruction is set or trimming was a no-op */
    if (g_app.overlay_query[0] != '\0') {
        snprintf(g_app.ai_after_buf, sizeof(g_app.ai_after_buf), ";; AI: %s\n%s", g_app.overlay_query, trimmed);
    } else if (strcmp(trimmed, g_app.ai_before_buf) == 0) {
        snprintf(g_app.ai_after_buf, sizeof(g_app.ai_after_buf), ";; TODO: apply inline edit\n%s", trimmed);
    } else {
        snprintf(g_app.ai_after_buf, sizeof(g_app.ai_after_buf), "%s", trimmed);
    }

    if (dit_ai_inline_diff(g_app.ai_before_buf, g_app.ai_after_buf,
                           g_app.ai_diff_buf, (int32_t)sizeof(g_app.ai_diff_buf)) < 0) {
        g_app.ai_diff_buf[0] = '\0';
    }
}

static void accept_inline_edit(EditorTab *tab) {
    const char *label = g_app.overlay_query[0] ? g_app.overlay_query : "ctrl+k";
    dit_ckpt_save(&g_app.ckpts, label, g_app.ai_before_buf);

    char applied[DIT_CKPT_BUF];
    int32_t alen = dit_ai_apply_hunk(g_app.ai_before_buf, g_app.ai_after_buf, 1,
                                     applied, (int32_t)sizeof(applied));
    if (alen >= 0) {
        gb_init_from(&tab->buf, applied, alen);
        gb_move_cursor(&tab->buf, 0);
        tab->dirty = 1;
        tab_push_undo(tab);
        snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Applied AI edit");
    }
    g_app.overlay_mode = 0;
}

static void restore_latest_checkpoint(EditorTab *tab) {
    if (g_app.ckpts.count <= 0) {
        snprintf(g_app.status_msg, sizeof(g_app.status_msg), "No checkpoint");
        return;
    }
    char tmp[DIT_CKPT_BUF];
    int32_t n = dit_ckpt_restore(&g_app.ckpts, g_app.ckpts.count - 1, tmp, (int32_t)sizeof(tmp));
    if (n >= 0) {
        gb_init_from(&tab->buf, tmp, n);
        gb_move_cursor(&tab->buf, 0);
        tab->dirty = 1;
        tab_push_undo(tab);
        snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Restored checkpoint");
    }
}

static void draw_overlays(uint8_t *fb, int32_t w, int32_t h) {
    /* Autocomplete popup */
    if (g_app.ac_visible) {
        int32_t ox = 290, oy = 112, ow = 230, oh = 16 + AC_ITEM_COUNT * 18;
        dit_fb_fill_rect(fb, w, h, ox, oy, ow, oh, COL_SIDEBAR);
        dit_fb_draw_border(fb, w, h, ox, oy, ow, oh, COL_ACCENT);
        for (int32_t i = 0; i < AC_ITEM_COUNT; i++) {
            int32_t ry = oy + 8 + i * 18;
            if (i == g_app.ac_sel) dit_fb_fill_rect(fb, w, h, ox + 2, ry - 2, ow - 4, 17, COL_ACCENT);
            dit_fb_draw_text(fb, w, h, ox + 10, ry, k_ac_items[i], (i == g_app.ac_sel) ? COL_TEXT_BRIGHT : COL_TEXT);
        }
    }
    if (g_app.overlay_mode == 0) return;
    if (g_app.overlay_mode == 1) {
        /* Find in File bar (top right) */
        int32_t ox = w - 340, oy = 68, ow = 310, oh = 34;
        dit_fb_fill_rect(fb, w, h, ox, oy, ow, oh, COL_SIDEBAR);
        dit_fb_draw_border(fb, w, h, ox, oy, ow, oh, COL_ACCENT);
        char line[96];
        snprintf(line, sizeof(line), "Find: %s  (%d)", g_app.overlay_query, g_app.find_match_count);
        dit_fb_draw_text_max(fb, w, h, ox + 10, oy + 11, line, 36, COL_TEXT_BRIGHT);
        return;
    }
    if (g_app.overlay_mode == 6) {
        /* Inline Edit (Ctrl+K) modal with Diff Preview */
        int32_t ow = 520, ox = (w - ow) / 2, oy = 46, oh = 248;
        dit_fb_fill_rect(fb, w, h, ox, oy, ow, oh, COL_SIDEBAR);
        dit_fb_draw_border(fb, w, h, ox, oy, ow, oh, COL_ACCENT);

        char prompt[112];
        snprintf(prompt, sizeof(prompt), "Inline Edit (Ctrl+K): %s", g_app.overlay_query);
        dit_fb_draw_text_max(fb, w, h, ox + 12, oy + 10, prompt, 62, COL_TEXT_BRIGHT);
        dit_fb_fill_rect(fb, w, h, ox + 1, oy + 32, ow - 2, 1, COL_PANEL_BDR);

        const char *dp = g_app.ai_diff_buf;
        int32_t row = 0;
        int32_t max_chars = (ow - 28) / DIT_FONT_W;
        while (*dp && row < 8) {
            const char *nl = strchr(dp, '\n');
            int32_t llen = nl ? (int32_t)(nl - dp) : (int32_t)strlen(dp);
            int32_t ry = oy + 40 + row * 20;
            int32_t fg = COL_TEXT_MUTED;
            if (llen > 0 && dp[0] == '+') {
                dit_fb_fill_rect(fb, w, h, ox + 6, ry - 2, ow - 12, 18, COL_DIFF_CUR);
                fg = COL_GREEN;
            } else if (llen > 0 && dp[0] == '-') {
                dit_fb_fill_rect(fb, w, h, ox + 6, ry - 2, ow - 12, 18, 0x3E1E20);
                fg = COL_RED;
            }
            if (llen > 0) {
                dit_fb_draw_text_max(fb, w, h, ox + 12, ry, dp,
                                     llen < max_chars ? llen : max_chars, fg);
            }
            row++;
            if (!nl) break;
            dp = nl + 1;
        }

        /* Action buttons: Accept / Reject */
        int32_t by = oy + oh - 32;
        dit_fb_fill_rect(fb, w, h, ox + 1, by - 8, ow - 2, 1, COL_PANEL_BDR);
        dit_fb_fill_rect(fb, w, h, ox + 12, by, 124, 22, COL_BTN_GREEN);
        dit_fb_draw_text(fb, w, h, ox + 22, by + 5, "Enter: Accept", COL_TEXT_BRIGHT);
        dit_fb_fill_rect(fb, w, h, ox + 146, by, 110, 22, COL_BTN_BG);
        dit_fb_draw_border(fb, w, h, ox + 146, by, 110, 22, COL_PANEL_BDR);
        dit_fb_draw_text(fb, w, h, ox + 157, by + 5, "Esc: Reject", COL_TEXT_BRIGHT);
        return;
    }
    /* Centered modal overlay (Quick Open / Workspace Search / Command Palette / Go to Line) */
    int32_t ow = 440, ox = (w - ow) / 2, oy = 46;
    const char *hdr = (g_app.overlay_mode == 2) ? "Workspace Search"
                    : (g_app.overlay_mode == 3) ? "Quick Open"
                    : (g_app.overlay_mode == 4) ? "Command Palette"
                    : "Go to Line";
    int32_t max_rows = (g_app.overlay_mode == 5) ? 0 : 8;
    int32_t oh = 44 + max_rows * 20;
    dit_fb_fill_rect(fb, w, h, ox, oy, ow, oh, COL_SIDEBAR);
    dit_fb_draw_border(fb, w, h, ox, oy, ow, oh, COL_ACCENT);
    char prompt[96];
    snprintf(prompt, sizeof(prompt), "%s: %s", hdr, g_app.overlay_query);
    dit_fb_draw_text_max(fb, w, h, ox + 12, oy + 10, prompt, 50, COL_TEXT_BRIGHT);
    dit_fb_fill_rect(fb, w, h, ox + 1, oy + 32, ow - 2, 1, COL_PANEL_BDR);
    int32_t row = 0;
    if (g_app.overlay_mode == 2 || g_app.overlay_mode == 3) {
        for (int32_t i = 0; i < SIDEBAR_FILE_COUNT && row < max_rows; i++) {
            if (!str_contains_ci(k_sidebar_files[i], g_app.overlay_query)) continue;
            int32_t ry = oy + 38 + row * 20;
            if (row == g_app.overlay_sel) dit_fb_fill_rect(fb, w, h, ox + 4, ry - 2, ow - 8, 18, COL_ACCENT);
            dit_fb_draw_text_max(fb, w, h, ox + 14, ry, k_sidebar_files[i], 48, (row == g_app.overlay_sel) ? COL_TEXT_BRIGHT : COL_TEXT);
            row++;
        }
    } else if (g_app.overlay_mode == 4) {
        for (int32_t i = 0; i < PALETTE_ITEM_COUNT && row < max_rows; i++) {
            if (!str_contains_ci(k_palette_items[i], g_app.overlay_query)) continue;
            int32_t ry = oy + 38 + row * 20;
            if (row == g_app.overlay_sel) dit_fb_fill_rect(fb, w, h, ox + 4, ry - 2, ow - 8, 18, COL_ACCENT);
            dit_fb_draw_text_max(fb, w, h, ox + 14, ry, k_palette_items[i], 48, (row == g_app.overlay_sel) ? COL_TEXT_BRIGHT : COL_TEXT);
            row++;
        }
    }
}

/* --- Cross-Platform Context Menu (Right-Click: Editor, Tab Bar, Explorer) --- */
#define CTX_W 236
#define CTX_ROW_H 20

static const char *k_ctx_editor[] = {
    "Autocomplete       ^Space",
    "Inline AI Edit     ^K",
    "Find in File       ^F",
    "Search Workspace   ^+F",
    "Go to Line         ^G",
    "Toggle Comment     ^/",
    "Save Checkpoint",
    "Rollback Checkpoint",
    "Save File          ^S",
    "Command Palette    ^+P",
};
#define CTX_EDITOR_COUNT 10

static const char *k_ctx_tab[] = {
    "Save File          ^S",
    "Reload from Disk",
    "Command Palette    ^+P",
};
#define CTX_TAB_COUNT 3

static const char *k_ctx_explorer[] = {
    "Open File",
    "Toggle Collapse",
    "Quick Open         ^P",
    "Search Workspace   ^+F",
};
#define CTX_EXPLORER_COUNT 4

static int32_t ctx_item_count(int32_t kind) {
    if (kind == 1) return CTX_EDITOR_COUNT;
    if (kind == 2) return CTX_TAB_COUNT;
    if (kind == 3) return CTX_EXPLORER_COUNT;
    return 0;
}

static const char *ctx_item_label(int32_t kind, int32_t idx) {
    if (kind == 1 && idx >= 0 && idx < CTX_EDITOR_COUNT) return k_ctx_editor[idx];
    if (kind == 2 && idx >= 0 && idx < CTX_TAB_COUNT) return k_ctx_tab[idx];
    if (kind == 3 && idx >= 0 && idx < CTX_EXPLORER_COUNT) return k_ctx_explorer[idx];
    return "";
}

static void ctx_menu_bounds(int32_t w, int32_t h, int32_t *ox, int32_t *oy, int32_t *ow, int32_t *oh) {
    int32_t cnt = ctx_item_count(g_app.ctx_kind);
    *ow = CTX_W;
    *oh = 8 + cnt * CTX_ROW_H;
    int32_t x = g_app.ctx_x;
    int32_t y = g_app.ctx_y;
    if (x + *ow > w - 4) x = w - *ow - 4;
    if (y + *oh > h - 4) y = h - *oh - 4;
    if (x < 4) x = 4;
    if (y < 4) y = 4;
    *ox = x;
    *oy = y;
}

static void execute_ctx_action(int32_t kind, int32_t idx) {
    EditorTab *tab = &g_app.tabs[g_app.active_tab];
    g_app.ctx_visible = 0;

    if (kind == 1) {
        switch (idx) {
            case 0: g_app.ac_visible = 1; g_app.ac_sel = 0; break;
            case 1:
                g_app.overlay_mode = 6;
                g_app.overlay_query[0] = '\0';
                g_app.overlay_sel = 0;
                update_inline_edit_preview(tab);
                break;
            case 2:
                g_app.overlay_mode = 1;
                g_app.overlay_query[0] = '\0';
                g_app.find_match_count = 0;
                break;
            case 3:
                g_app.overlay_mode = 2;
                g_app.overlay_query[0] = '\0';
                g_app.overlay_sel = 0;
                break;
            case 4:
                g_app.overlay_mode = 5;
                g_app.overlay_query[0] = '\0';
                break;
            case 5: toggle_line_comment(tab); break;
            case 6: {
                char snap[DIT_CKPT_BUF];
                gb_flatten(&tab->buf, snap, DIT_CKPT_BUF);
                dit_ckpt_save(&g_app.ckpts, "manual", snap);
                snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Saved checkpoint");
                break;
            }
            case 7: restore_latest_checkpoint(tab); break;
            case 8: tab_save(tab); break;
            case 9:
                g_app.overlay_mode = 4;
                g_app.overlay_query[0] = '\0';
                g_app.overlay_sel = 0;
                break;
            default: break;
        }
    } else if (kind == 2) {
        if (g_app.ctx_target_idx >= 0 && g_app.ctx_target_idx < DIT_MAX_TABS) {
            g_app.active_tab = g_app.ctx_target_idx;
            tab = &g_app.tabs[g_app.active_tab];
        }
        switch (idx) {
            case 0: tab_save(tab); break;
            case 1:
                tab_load(tab, tab->path, tab->label, ";; File not found\n");
                snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Reloaded %s", tab->label);
                break;
            case 2:
                g_app.overlay_mode = 4;
                g_app.overlay_query[0] = '\0';
                g_app.overlay_sel = 0;
                break;
            default: break;
        }
    } else if (kind == 3) {
        switch (idx) {
            case 0:
                if (g_app.ctx_target_idx >= 0 && g_app.ctx_target_idx < SIDEBAR_FILE_COUNT) {
                    const char *fpath = k_sidebar_files[g_app.ctx_target_idx];
                    const char *slash = strrchr(fpath, '/');
                    tab_load(tab, fpath, slash ? slash + 1 : fpath, ";; File not found\n");
                }
                break;
            case 1: g_app.explorer_collapsed = !g_app.explorer_collapsed; break;
            case 2:
                g_app.overlay_mode = 3;
                g_app.overlay_query[0] = '\0';
                g_app.overlay_sel = 0;
                break;
            case 3:
                g_app.overlay_mode = 2;
                g_app.overlay_query[0] = '\0';
                g_app.overlay_sel = 0;
                break;
            default: break;
        }
    }
}

static void draw_context_menu(uint8_t *fb, int32_t w, int32_t h) {
    if (!g_app.ctx_visible) return;
    int32_t cnt = ctx_item_count(g_app.ctx_kind);
    if (cnt <= 0) return;
    int32_t ox = 0, oy = 0, ow = 0, oh = 0;
    ctx_menu_bounds(w, h, &ox, &oy, &ow, &oh);
    dit_fb_fill_rect(fb, w, h, ox + 2, oy + 2, ow, oh, 0x101010);
    dit_fb_fill_rect(fb, w, h, ox, oy, ow, oh, COL_SIDEBAR);
    dit_fb_draw_border(fb, w, h, ox, oy, ow, oh, COL_ACCENT);
    for (int32_t i = 0; i < cnt; i++) {
        int32_t ry = oy + 4 + i * CTX_ROW_H;
        if (i == g_app.ctx_sel) {
            dit_fb_fill_rect(fb, w, h, ox + 3, ry, ow - 6, CTX_ROW_H - 1, COL_ACCENT);
        }
        dit_fb_draw_text_max(fb, w, h, ox + 10, ry + 4, ctx_item_label(g_app.ctx_kind, i),
                             (ow - 20) / DIT_FONT_W, (i == g_app.ctx_sel) ? COL_TEXT_BRIGHT : COL_TEXT);
    }
}

static void on_draw(void *ctx, int32_t width, int32_t height) {
    render_frame(width, height);
    draw_overlays(g_app.fb, g_app.fb_w, g_app.fb_h);
    draw_context_menu(g_app.fb, g_app.fb_w, g_app.fb_h);
    dd_blit_rgb24(ctx, g_app.fb, g_app.fb_w, g_app.fb_h);
}

static void on_key(int32_t keyval, int32_t mods) {
    g_app.last_key = keyval;
    EditorTab *tab = &g_app.tabs[g_app.active_tab];

    /* Escape closes any active overlay, autocomplete popup, or context menu */
    if (keyval == KEY_ESCAPE) {
        if (g_app.overlay_mode == 6) {
            snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Rejected AI edit");
        }
        g_app.overlay_mode = 0;
        g_app.ac_visible = 0;
        g_app.ctx_visible = 0;
        dd_platform_request_redraw();
        return;
    }

    /* Context menu keyboard navigation */
    if (g_app.ctx_visible) {
        int32_t cnt = ctx_item_count(g_app.ctx_kind);
        if (cnt > 0 && keyval == KEY_UP) {
            g_app.ctx_sel = (g_app.ctx_sel + cnt - 1) % cnt;
            dd_platform_request_redraw(); return;
        }
        if (cnt > 0 && keyval == KEY_DOWN) {
            g_app.ctx_sel = (g_app.ctx_sel + 1) % cnt;
            dd_platform_request_redraw(); return;
        }
        if (keyval == KEY_RETURN || keyval == '\n' || keyval == '\r') {
            execute_ctx_action(g_app.ctx_kind, g_app.ctx_sel);
            dd_platform_request_redraw(); return;
        }
    }

    /* Autocomplete popup handling */
    if (g_app.ac_visible) {
        if (keyval == KEY_UP) {
            g_app.ac_sel = (g_app.ac_sel + AC_ITEM_COUNT - 1) % AC_ITEM_COUNT;
            dd_platform_request_redraw(); return;
        }
        if (keyval == KEY_DOWN) {
            g_app.ac_sel = (g_app.ac_sel + 1) % AC_ITEM_COUNT;
            dd_platform_request_redraw(); return;
        }
        if (keyval == KEY_RETURN || keyval == '\n' || keyval == '\r' || keyval == KEY_TAB) {
            accept_autocomplete(tab);
            dd_platform_request_redraw(); return;
        }
    }

    /* Active overlay modal input (Find, Workspace Search, Quick Open, Palette, Go to Line, Inline Edit) */
    if (g_app.overlay_mode != 0 && !(mods & DIT_MOD_CTRL)) {
        if (keyval == KEY_UP && g_app.overlay_sel > 0) {
            g_app.overlay_sel--;
        } else if (keyval == KEY_DOWN && g_app.overlay_sel < 7) {
            g_app.overlay_sel++;
        } else if (keyval == 0x08 || keyval == 0x7F || keyval == KEY_BACKSPACE) {
            size_t ql = strlen(g_app.overlay_query);
            if (ql > 0) g_app.overlay_query[ql - 1] = '\0';
            g_app.overlay_sel = 0;
            if (g_app.overlay_mode == 1) run_find_in_tab(tab, g_app.overlay_query, 0);
            else if (g_app.overlay_mode == 6) update_inline_edit_preview(tab);
        } else if (keyval == KEY_RETURN || keyval == '\n' || keyval == '\r') {
            if (g_app.overlay_mode == 1) {
                run_find_in_tab(tab, g_app.overlay_query, 1);
            } else if (g_app.overlay_mode == 5) {
                jump_to_line_num(tab, atoi(g_app.overlay_query));
                g_app.overlay_mode = 0;
            } else if (g_app.overlay_mode == 6) {
                accept_inline_edit(tab);
            } else if (g_app.overlay_mode == 2 || g_app.overlay_mode == 3) {
                int32_t row = 0;
                for (int32_t i = 0; i < SIDEBAR_FILE_COUNT; i++) {
                    if (!str_contains_ci(k_sidebar_files[i], g_app.overlay_query)) continue;
                    if (row == g_app.overlay_sel) {
                        const char *fpath = k_sidebar_files[i];
                        const char *slash = strrchr(fpath, '/');
                        tab_load(tab, fpath, slash ? slash + 1 : fpath, ";; File not found\n");
                        break;
                    }
                    row++;
                }
                g_app.overlay_mode = 0;
            } else if (g_app.overlay_mode == 4) {
                int32_t row = 0;
                for (int32_t i = 0; i < PALETTE_ITEM_COUNT; i++) {
                    if (!str_contains_ci(k_palette_items[i], g_app.overlay_query)) continue;
                    if (row == g_app.overlay_sel) { execute_palette_cmd(tab, i); break; }
                    row++;
                }
            }
        } else if (keyval >= 0x20 && keyval <= 0x7E) {
            size_t ql = strlen(g_app.overlay_query);
            if (ql + 1 < sizeof(g_app.overlay_query)) {
                g_app.overlay_query[ql] = (char)keyval;
                g_app.overlay_query[ql + 1] = '\0';
            }
            g_app.overlay_sel = 0;
            if (g_app.overlay_mode == 1) run_find_in_tab(tab, g_app.overlay_query, 0);
            else if (g_app.overlay_mode == 6) update_inline_edit_preview(tab);
        }
        dd_platform_request_redraw();
        return;
    }

    /* IDE overlay & editing shortcuts */
    if ((mods & DIT_MOD_CTRL) && keyval == ' ') {
        g_app.ac_visible = !g_app.ac_visible;
        g_app.ac_sel = 0;
        dd_platform_request_redraw(); return;
    }
    if ((mods & DIT_MOD_CTRL) && (keyval == 'k' || keyval == 'K')) {
        g_app.overlay_mode = 6;
        g_app.overlay_query[0] = '\0';
        g_app.overlay_sel = 0;
        update_inline_edit_preview(tab);
        dd_platform_request_redraw(); return;
    }
    if ((mods & DIT_MOD_CTRL) && (keyval == 'f' || keyval == 'F')) {
        g_app.overlay_mode = (mods & DIT_MOD_SHIFT) ? 2 : 1;
        g_app.overlay_query[0] = '\0';
        g_app.overlay_sel = 0;
        g_app.find_match_count = 0;
        dd_platform_request_redraw(); return;
    }
    if ((mods & DIT_MOD_CTRL) && (keyval == 'p' || keyval == 'P')) {
        g_app.overlay_mode = (mods & DIT_MOD_SHIFT) ? 4 : 3;
        g_app.overlay_query[0] = '\0';
        g_app.overlay_sel = 0;
        dd_platform_request_redraw(); return;
    }
    if ((mods & DIT_MOD_CTRL) && (keyval == 'g' || keyval == 'G')) {
        g_app.overlay_mode = 5;
        g_app.overlay_query[0] = '\0';
        dd_platform_request_redraw(); return;
    }
    if ((mods & DIT_MOD_CTRL) && keyval == '/') {
        toggle_line_comment(tab);
        dd_platform_request_redraw(); return;
    }

    /* Panel shortcuts: F1..F5 or Ctrl+1..5 */
    if (keyval >= KEY_F1 && keyval <= KEY_F5) {
        g_app.active_panel = keyval - KEY_F1;
        dd_platform_request_redraw();
        return;
    }
    if ((mods & DIT_MOD_CTRL) && keyval >= '1' && keyval <= '5') {
        g_app.active_panel = keyval - '1';
        dd_platform_request_redraw();
        return;
    }
    if ((mods & DIT_MOD_CTRL) && (keyval == 's' || keyval == 'S')) {
        tab_save(tab);
        dd_platform_request_redraw();
        return;
    }
    if ((mods & DIT_MOD_CTRL) && (keyval == 'z' || keyval == 'Z')) {
        if (mods & DIT_MOD_SHIFT) tab_redo(tab);
        else tab_undo(tab);
        dd_platform_request_redraw();
        return;
    }
    if ((mods & DIT_MOD_CTRL) && (keyval == 'y' || keyval == 'Y')) {
        tab_redo(tab);
        dd_platform_request_redraw();
        return;
    }

    /* Navigation */
    if (keyval == KEY_LEFT) {
        gb_move_cursor(&tab->buf, tab->buf.gap_start - 1);
    } else if (keyval == KEY_RIGHT) {
        gb_move_cursor(&tab->buf, tab->buf.gap_start + 1);
    } else if (keyval == KEY_UP) {
        move_cursor_vertical(&tab->buf, -1);
    } else if (keyval == KEY_DOWN) {
        move_cursor_vertical(&tab->buf, 1);
    } else if (keyval == KEY_HOME) {
        move_cursor_line_edge(&tab->buf, 0);
    } else if (keyval == KEY_END) {
        move_cursor_line_edge(&tab->buf, 1);
    } else if (keyval == 0x08 || keyval == 0x7F || keyval == KEY_BACKSPACE) {
        if (gb_backspace(&tab->buf)) {
            tab->dirty = 1;
            tab_push_undo(tab);
        }
    } else if (keyval == KEY_DELETE) {
        if (gb_delete(&tab->buf)) {
            tab->dirty = 1;
            tab_push_undo(tab);
        }
    } else if (keyval == '\n' || keyval == '\r' || keyval == KEY_RETURN) {
        if (gb_insert_char(&tab->buf, '\n')) {
            tab->dirty = 1;
            tab_push_undo(tab);
        }
    } else if (!(mods & DIT_MOD_CTRL) && keyval >= 0x20 && keyval <= 0x7E) {
        if (gb_insert_char(&tab->buf, (char)keyval)) {
            tab->dirty = 1;
            tab_push_undo(tab);
        }
    }
    dd_platform_request_redraw();
}

static void on_mouse_down(int32_t x, int32_t y, int32_t button) {
    g_app.mouse_x = x;
    g_app.mouse_y = y;

    int32_t w = g_app.win_w > 0 ? g_app.win_w : DIT_WIN_W;
    int32_t h = g_app.win_h > 0 ? g_app.win_h : DIT_WIN_H;
    int32_t status_y = h - 25;
    int32_t panel_h = (h >= 500) ? 141 : (h / 3);
    int32_t panel_y = status_y - panel_h;

    /* If context menu is open, handle click inside item or dismiss */
    if (g_app.ctx_visible && button != 3) {
        int32_t ox = 0, oy = 0, ow = 0, oh = 0;
        ctx_menu_bounds(w, h, &ox, &oy, &ow, &oh);
        if (x >= ox && x < ox + ow && y >= oy && y < oy + oh) {
            int32_t idx = (y - (oy + 4)) / CTX_ROW_H;
            if (idx >= 0 && idx < ctx_item_count(g_app.ctx_kind)) {
                execute_ctx_action(g_app.ctx_kind, idx);
                dd_platform_request_redraw();
                return;
            }
        }
        g_app.ctx_visible = 0;
        dd_platform_request_redraw();
        return;
    }

    /* Right-click (button 3) opens cross-platform context menu */
    if (button == 3) {
        g_app.ctx_x = x;
        g_app.ctx_y = y;
        g_app.ctx_sel = 0;
        g_app.ctx_target_idx = -1;
        if (y >= 28 && y < 62 && x >= 224) {
            g_app.ctx_kind = 2; /* Tab bar */
            if (x < 354) g_app.ctx_target_idx = 0;
            else if (x < 468) g_app.ctx_target_idx = 1;
            else if (x < 566) g_app.ctx_target_idx = 2;
            g_app.ctx_visible = 1;
        } else if (x >= 44 && x < 224 && y >= 28 && y < status_y) {
            g_app.ctx_kind = 3; /* Explorer */
            if (!g_app.explorer_collapsed && y >= 80) {
                int32_t idx = (y - 80) / 24;
                if (idx >= 0 && idx < SIDEBAR_FILE_COUNT) g_app.ctx_target_idx = idx;
            }
            g_app.ctx_visible = 1;
        } else if (x >= 224 && y >= 62 && y < panel_y) {
            g_app.ctx_kind = 1; /* Editor */
            g_app.ctx_visible = 1;
        } else {
            g_app.ctx_visible = 0;
        }
        dd_platform_request_redraw();
        return;
    }

    /* Inline Edit (Ctrl+K) modal button hit-testing */
    if (g_app.overlay_mode == 6) {
        int32_t ow = 520, ox = (w - ow) / 2, oy = 46, oh = 248;
        int32_t by = oy + oh - 32;
        if (y >= by && y < by + 22) {
            if (x >= ox + 12 && x < ox + 136) {
                accept_inline_edit(&g_app.tabs[g_app.active_tab]);
                dd_platform_request_redraw();
                return;
            }
            if (x >= ox + 146 && x < ox + 256) {
                g_app.overlay_mode = 0;
                snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Rejected AI edit");
                dd_platform_request_redraw();
                return;
            }
        }
        return;
    }

    /* Activity bar icons */
    if (x < 44 && y >= 28 && y < status_y) {
        int32_t idx = (y - 36) / 48;
        if (idx >= 0 && idx < 5) g_app.active_act = idx;
    }

    /* Explorer sidebar folder toggle & file clicks */
    if (x >= 44 && x < 224 && y >= 54 && y < 80) {
        g_app.explorer_collapsed = !g_app.explorer_collapsed;
        dd_platform_request_redraw();
        return;
    }
    if (!g_app.explorer_collapsed && x >= 44 && x < 224 && y >= 80 && y < status_y) {
        int32_t idx = (y - 80) / 24;
        if (idx >= 0 && idx < SIDEBAR_FILE_COUNT) {
            const char *fpath = k_sidebar_files[idx];
            int32_t matched = -1;
            for (int32_t ti = 0; ti < DIT_MAX_TABS; ti++) {
                if (strcmp(g_app.tabs[ti].path, fpath) == 0) {
                    matched = ti;
                    break;
                }
            }
            if (matched >= 0) {
                g_app.active_tab = matched;
            } else {
                const char *slash = strrchr(fpath, '/');
                const char *label = slash ? slash + 1 : fpath;
                tab_load(&g_app.tabs[g_app.active_tab], fpath, label, ";; File not found\n");
            }
        }
    }

    /* Top tab bar hit-test (y=28..62) */
    if (y >= 28 && y < 62 && x >= 224) {
        if (x < 354) g_app.active_tab = 0;
        else if (x < 468) g_app.active_tab = 1;
        else if (x < 566) g_app.active_tab = 2;
    }

    /* Bottom panel tab bar hit-test */
    if (y >= panel_y && y < panel_y + 32 && x >= 224) {
        if (x < 316) g_app.active_panel = 0;
        else if (x < 380) g_app.active_panel = 1;
        else if (x < 444) g_app.active_panel = 2;
        else if (x < 508) g_app.active_panel = 3;
        else if (x < 560) g_app.active_panel = 4;
    }

    /* TERMINAL Auto-Fix button */
    if (g_app.active_panel == 0) {
        int32_t af_w = 82, af_h = 22;
        int32_t af_x = w - af_w - 18;
        int32_t af_y = panel_y + 38;
        if (x >= af_x && x < af_x + af_w && y >= af_y && y < af_y + af_h) {
            dit_ai_terminal_autofix_prompt(g_app.term_buf, g_app.ai_prompt_buf,
                                           (int32_t)sizeof(g_app.ai_prompt_buf));
            g_app.active_panel = 4;
            snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Auto-Fix sent to AI");
            dd_platform_request_redraw();
            return;
        }
    }

    /* Kanban card click -> advance column */
    if (g_app.active_panel == 2 && y >= panel_y + 64 && y < status_y - 8 && x >= 240) {
        int32_t col_gap = 14;
        int32_t col_w = (w - 224 - 32 - col_gap * 2) / 3;
        if (col_w < 120) col_w = 120;
        int32_t rel_x = x - 240;
        int32_t col = rel_x / (col_w + col_gap);
        if (col >= 0 && col < 3) {
            int32_t row_idx = (y - (panel_y + 68)) / 30;
            int32_t seen = 0;
            for (int32_t k = 0; k < DIT_MAX_CARDS; k++) {
                if (g_app.cards[k].col != col) continue;
                if (seen == row_idx) {
                    g_app.cards[k].col = (g_app.cards[k].col + 1) % 3;
                    break;
                }
                seen++;
            }
        }
    }

    /* MERGE buttons */
    if (g_app.active_panel == 3 && y >= panel_y + 36 && y < panel_y + 62 && x >= 240) {
        if (x < 370) g_app.merge_choice = 1;
        else if (x < 516) g_app.merge_choice = 2;
        else if (x < 630) g_app.merge_choice = 3;
    }

    /* AI mode pills, Save Ckpt, and Rollback */
    if (g_app.active_panel == 4 && y >= panel_y + 36 && y < panel_y + 62 && x >= 240) {
        if (x < 296) g_app.ai_mode = 0;
        else if (x < 360) g_app.ai_mode = 1;
        else if (x < 424) g_app.ai_mode = 2;
        else if (x >= 608 && x < 694) {
            char snap[DIT_CKPT_BUF];
            gb_flatten(&g_app.tabs[g_app.active_tab].buf, snap, DIT_CKPT_BUF);
            dit_ckpt_save(&g_app.ckpts, "manual", snap);
            snprintf(g_app.status_msg, sizeof(g_app.status_msg), "Saved checkpoint");
        } else if (x >= 702 && x < 782) {
            restore_latest_checkpoint(&g_app.tabs[g_app.active_tab]);
        }
    }

    dd_platform_request_redraw();
}

static void on_mouse_move(int32_t x, int32_t y, int32_t button) {
    (void)button;
    g_app.mouse_x = x;
    g_app.mouse_y = y;
    if (g_app.ctx_visible) {
        int32_t w = g_app.win_w > 0 ? g_app.win_w : DIT_WIN_W;
        int32_t h = g_app.win_h > 0 ? g_app.win_h : DIT_WIN_H;
        int32_t ox = 0, oy = 0, ow = 0, oh = 0;
        ctx_menu_bounds(w, h, &ox, &oy, &ow, &oh);
        if (x >= ox && x < ox + ow && y >= oy + 4 && y < oy + oh - 4) {
            int32_t idx = (y - (oy + 4)) / CTX_ROW_H;
            if (idx >= 0 && idx < ctx_item_count(g_app.ctx_kind) && idx != g_app.ctx_sel) {
                g_app.ctx_sel = idx;
                dd_platform_request_redraw();
            }
        }
    }
}

static void on_scroll(int32_t dx, int32_t dy) {
    (void)dx;
    EditorTab *tab = &g_app.tabs[g_app.active_tab];
    tab->scroll_line += dy;
    if (tab->scroll_line < 0) tab->scroll_line = 0;
    dd_platform_request_redraw();
}

static void on_resize(int32_t width, int32_t height) {
    render_frame(width, height);
    dd_platform_request_redraw();
}

static void init_app_state(void) {
    memset(&g_app, 0, sizeof(g_app));
    g_app.active_tab = 0;
    g_app.active_panel = 2; /* Showcase TASKS/Kanban */
    g_app.active_act = 0;
    g_app.win_w = DIT_WIN_W;
    g_app.win_h = DIT_WIN_H;

    dit_ckpt_init(&g_app.ckpts);
    snprintf(g_app.term_buf, sizeof(g_app.term_buf),
             "build: ok\nerror: missing semicolon at line 12\n");
    g_app.ai_prompt_buf[0] = '\0';

    tab_load(&g_app.tabs[0], "examples/demo.dt", "demo.dt", k_fallback_demo);
    tab_load(&g_app.tabs[1], "src/buffer.dt", "buffer.dt", k_fallback_buf);
    tab_load(&g_app.tabs[2], "src/ai.dt", "ai.dt", k_fallback_ai);

    g_app.cards[0] = (KanbanCard){ "Wire LSP loop",    0, COL_BLUE_LIGHT };
    g_app.cards[1] = (KanbanCard){ "PTY terminal",     0, COL_BLUE_LIGHT };
    g_app.cards[2] = (KanbanCard){ "Add UTF-8 buffer", 1, COL_YELLOW };
    g_app.cards[3] = (KanbanCard){ "CI 3-OS pass",     2, COL_GREEN };
    g_app.cards[4] = (KanbanCard){ "Pure-Dit engine",  2, COL_GREEN };
}

int main(void) {
    init_app_state();
    g_app.fb_w = DIT_WIN_W;
    g_app.fb_h = DIT_WIN_H;
    g_app.fb = (uint8_t *)calloc((size_t)DIT_WIN_W * DIT_WIN_H * 3, 1);
    if (!g_app.fb) {
        fprintf(stderr, "error: failed to allocate %dx%d framebuffer\n", DIT_WIN_W, DIT_WIN_H);
        return 1;
    }

    DDCallbacks cbs;
    memset(&cbs, 0, sizeof(cbs));
    cbs.on_draw = on_draw;
    cbs.on_key = on_key;
    cbs.on_mouse_down = on_mouse_down;
    cbs.on_mouse_move = on_mouse_move;
    cbs.on_scroll = on_scroll;
    cbs.on_resize = on_resize;

    int rc = dd_platform_run_app("DitEditor (Pure Dit + DitDesktop)", DIT_WIN_W, DIT_WIN_H, &cbs);
    free(g_app.fb);
    return rc;
}

#ifdef DIT_DD_HEADLESS_TEST
static int g_blit_called = 0;

static void maybe_dump_ppm(const char *path) {
    if (!path || !*path || !g_app.fb) return;
    FILE *fp = fopen(path, "wb");
    if (!fp) return;
    fprintf(fp, "P6\n%d %d\n255\n", g_app.fb_w, g_app.fb_h);
    fwrite(g_app.fb, 1, (size_t)g_app.fb_w * (size_t)g_app.fb_h * 3, fp);
    fclose(fp);
}

int dd_platform_run_app(const char *title, int32_t width, int32_t height, const DDCallbacks *cbs) {
    (void)title;
    if (!cbs || !cbs->on_draw) return 1;

    /* Compatibility smoke check against pure-Dit rasterizer */
    int32_t dit_px = dit_f45(0, 0, 0, 0);
    if (((dit_px >> 16) & 0xFF) != 0x32) return 10;

    /* Initial draw (TASKS panel) */
    g_blit_called = 0;
    cbs->on_draw(&g_blit_called, width, height);
    if (g_blit_called != 1) return 1;

    /* Dump initial screenshot if DIT_DUMP_PPM is set */
    maybe_dump_ppm(getenv("DIT_DUMP_PPM"));

    uint8_t r0 = g_app.fb[(475 * g_app.fb_w + 260) * 3 + 0];
    uint8_t g0 = g_app.fb[(475 * g_app.fb_w + 260) * 3 + 1];
    uint8_t b0 = g_app.fb[(475 * g_app.fb_w + 260) * 3 + 2];

    /* Test typing 'X' into active buffer and verify length increased by 1 */
    int32_t len_before = gb_len(&g_app.tabs[0].buf);
    if (cbs->on_key) cbs->on_key('X', 0);
    int32_t len_after = gb_len(&g_app.tabs[0].buf);
    if (len_after != len_before + 1) return 4;

    /* Test Undo restores original length */
    if (cbs->on_key) cbs->on_key('z', DIT_MOD_CTRL);
    if (gb_len(&g_app.tabs[0].buf) != len_before) return 5;

    /* Test switching active_panel (TASKS -> MERGE) via F4 and verify pixel (260, 475) changes */
    if (cbs->on_key) cbs->on_key(KEY_F4, 0);
    g_blit_called = 0;
    cbs->on_draw(&g_blit_called, width, height);
    if (g_blit_called != 1) return 1;
    uint8_t r1 = g_app.fb[(475 * g_app.fb_w + 260) * 3 + 0];
    uint8_t g1 = g_app.fb[(475 * g_app.fb_w + 260) * 3 + 1];
    uint8_t b1 = g_app.fb[(475 * g_app.fb_w + 260) * 3 + 2];
    if (r0 == r1 && g0 == g1 && b0 == b1) return 2;

    /* Test Autocomplete (Ctrl+Space + Enter) inserts text, then Undo restores */
    if (cbs->on_key) {
        cbs->on_key(' ', DIT_MOD_CTRL);
        if (!g_app.ac_visible) return 11;
        cbs->on_key(KEY_RETURN, 0);
        if (g_app.ac_visible || gb_len(&g_app.tabs[0].buf) <= len_before) return 12;
        cbs->on_key('z', DIT_MOD_CTRL);
        if (gb_len(&g_app.tabs[0].buf) != len_before) return 13;
    }

    /* Test Find (Ctrl+F + query) finds matches and Esc closes */
    if (cbs->on_key) {
        cbs->on_key('f', DIT_MOD_CTRL);
        if (g_app.overlay_mode != 1) return 14;
        cbs->on_key('s', 0); cbs->on_key('r', 0); cbs->on_key('c', 0);
        if (g_app.find_match_count <= 0) return 15;
        cbs->on_key(KEY_ESCAPE, 0);
        if (g_app.overlay_mode != 0) return 16;
    }

    /* Test Quick Open (Ctrl+P), Command Palette (Ctrl+Shift+P), Go to Line (Ctrl+G), and Toggle Comment (Ctrl+/) */
    if (cbs->on_key) {
        cbs->on_key('p', DIT_MOD_CTRL);
        if (g_app.overlay_mode != 3) return 17;
        cbs->on_key('p', DIT_MOD_CTRL | DIT_MOD_SHIFT);
        if (g_app.overlay_mode != 4) return 18;
        cbs->on_key('g', DIT_MOD_CTRL);
        if (g_app.overlay_mode != 5) return 19;
        cbs->on_key(KEY_ESCAPE, 0);
        int32_t before_c = gb_len(&g_app.tabs[0].buf);
        cbs->on_key('/', DIT_MOD_CTRL);
        if (gb_len(&g_app.tabs[0].buf) == before_c) return 20;
        cbs->on_key('z', DIT_MOD_CTRL);
    }

    /* Test Ctrl+K Inline Edit (overlay_mode == 6), Enter saves checkpoint & updates buffer, Rollback restores exact length */
    if (cbs->on_key && cbs->on_mouse_down) {
        int32_t orig_len = gb_len(&g_app.tabs[0].buf);
        cbs->on_key('k', DIT_MOD_CTRL);
        if (g_app.overlay_mode != 6) return 21;
        if (g_app.ai_diff_buf[0] == '\0') return 22;
        cbs->on_key(KEY_RETURN, 0);
        if (g_app.overlay_mode != 0) return 23;
        if (g_app.ckpts.count < 1) return 24;
        if (gb_len(&g_app.tabs[0].buf) == orig_len) return 25;

        /* Switch to AI panel (F5 -> active_panel == 4) and click Rollback pill */
        cbs->on_key(KEY_F5, 0);
        if (g_app.active_panel != 4) return 26;
        int32_t panel_y = (height - 25) - ((height >= 500) ? 141 : (height / 3));
        cbs->on_mouse_down(740, panel_y + 48, 1);
        if (gb_len(&g_app.tabs[0].buf) != orig_len) return 27;
        if (strcmp(g_app.status_msg, "Restored checkpoint") != 0) return 28;

        /* Switch to TERMINAL panel (F1 -> active_panel == 0) and click Auto-Fix pill */
        cbs->on_key(KEY_F1, 0);
        if (g_app.active_panel != 0) return 29;
        cbs->on_mouse_down(width - 50, panel_y + 48, 1);
        if (g_app.active_panel != 4) return 30;
        if (g_app.ai_prompt_buf[0] == '\0') return 31;
        if (strstr(g_app.ai_prompt_buf, "missing semicolon") == NULL) return 32;
    }

    /* Test cross-platform right-click context menu (button == 3): Editor, Tab bar, Explorer */
    if (cbs->on_mouse_down && cbs->on_key) {
        /* Editor right-click opens kind=1; Down x2 -> Find in File, Enter opens Find overlay */
        cbs->on_mouse_down(400, 180, 3);
        if (!g_app.ctx_visible || g_app.ctx_kind != 1) return 33;
        cbs->on_key(KEY_DOWN, 0);
        cbs->on_key(KEY_DOWN, 0);
        cbs->on_key(KEY_RETURN, 0);
        if (g_app.ctx_visible || g_app.overlay_mode != 1) return 34;
        cbs->on_key(KEY_ESCAPE, 0);

        /* Tab bar right-click opens kind=2 */
        cbs->on_mouse_down(400, 40, 3);
        if (!g_app.ctx_visible || g_app.ctx_kind != 2 || g_app.ctx_target_idx != 1) return 35;
        cbs->on_key(KEY_ESCAPE, 0);
        if (g_app.ctx_visible) return 36;

        /* Explorer right-click opens kind=3 and outside click dismisses */
        cbs->on_mouse_down(120, 90, 3);
        if (!g_app.ctx_visible || g_app.ctx_kind != 3 || g_app.ctx_target_idx != 0) return 37;
        cbs->on_mouse_down(700, 200, 1);
        if (g_app.ctx_visible) return 38;
    }

    /* Test clicking tab 2 (buffer.dt) and verify active_tab == 1 */
    if (cbs->on_mouse_down) cbs->on_mouse_down(400, 40, 1);
    return (g_app.active_tab == 1) ? 0 : 3;
}

void dd_platform_request_redraw(void) {}

int dd_blit_rgb24(void *ctx, const uint8_t *rgb24, int32_t width, int32_t height) {
    if (!ctx || !rgb24 || width <= 0 || height <= 0) return -1;
    /* Verify pixel (0,0) titlebar background is non-zero (#323233) */
    if (rgb24[0] == 0x32 && rgb24[1] == 0x32 && rgb24[2] == 0x33) {
        *(int *)ctx = 1;
        return 0;
    }
    return -1;
}
#endif
