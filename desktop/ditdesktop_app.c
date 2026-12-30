/* DitEditor / desktop/ditdesktop_app.c
 * Cross-platform DitDesktop host for DitEditor's 100% pure-Dit UI rasterizer (src/desktop_v2.dt).
 * Zero AppKit, zero Electron — uses DitDesktop's shared C-ABI (DDCallbacks + dd_blit_rgb24).
 *
 * Build (Linux GTK4):
 *   ./diteditor dd-app
 * Headless link/smoke verify (no GTK4 needed):
 *   ./diteditor dd-check
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "../../DitDesktop/include/dit_desktop_common.h"

/* Pure-Dit reactive pixel rasterizer exported by src/desktop_v2.dt (f20..f49) */
extern int32_t dit_f45(int32_t x, int32_t y, int32_t active_tab, int32_t active_panel);

#define DIT_WIN_W 960
#define DIT_WIN_H 560

typedef struct {
    int32_t active_tab;    /* 0=DEMO.DT, 1=BUF.DT, 2=AI.DT */
    int32_t active_panel;  /* 0=TERM, 1=DEBUG, 2=TASKS, 3=MERGE, 4=AI */
    int32_t scroll_y;
    int32_t last_key;
    int32_t mouse_x;
    int32_t mouse_y;
    uint8_t *fb;           /* 960 * 560 * 3 RGB24 framebuffer */
} DitAppState;

static DitAppState g_app;

static void render_pure_dit_frame(int32_t w, int32_t h) {
    if (!g_app.fb) return;
    int32_t rw = (w > 0 && w < DIT_WIN_W) ? w : DIT_WIN_W;
    int32_t rh = (h > 0 && h < DIT_WIN_H) ? h : DIT_WIN_H;
    for (int32_t y = 0; y < rh; y++) {
        uint8_t *row = g_app.fb + (size_t)y * DIT_WIN_W * 3;
        for (int32_t x = 0; x < rw; x++) {
            int32_t rgb = dit_f45(x, y, g_app.active_tab, g_app.active_panel);
            row[x * 3 + 0] = (uint8_t)((rgb >> 16) & 0xFF);
            row[x * 3 + 1] = (uint8_t)((rgb >> 8) & 0xFF);
            row[x * 3 + 2] = (uint8_t)(rgb & 0xFF);
        }
    }
}

static void on_draw(void *ctx, int32_t width, int32_t height) {
    render_pure_dit_frame(width, height);
    dd_blit_rgb24(ctx, g_app.fb, DIT_WIN_W, DIT_WIN_H);
}

static void on_key(int32_t keyval, int32_t mods) {
    (void)mods;
    g_app.last_key = keyval;
    if (keyval == '1') g_app.active_panel = 0;
    else if (keyval == '2') g_app.active_panel = 1;
    else if (keyval == '3') g_app.active_panel = 2;
    else if (keyval == '4') g_app.active_panel = 3;
    else if (keyval == '5') g_app.active_panel = 4;
    dd_platform_request_redraw();
}

static void on_mouse_down(int32_t x, int32_t y, int32_t button) {
    (void)button;
    g_app.mouse_x = x;
    g_app.mouse_y = y;
    /* Top tab bar hit-test (y=28..62) */
    if (y >= 28 && y < 62 && x >= 224) {
        if (x < 354) g_app.active_tab = 0;
        else if (x < 468) g_app.active_tab = 1;
        else if (x < 566) g_app.active_tab = 2;
    }
    /* Bottom panel tab bar hit-test (y=394..426) */
    if (y >= 394 && y < 426 && x >= 224) {
        if (x < 300) g_app.active_panel = 0;
        else if (x < 372) g_app.active_panel = 1;
        else if (x < 448) g_app.active_panel = 2;
        else if (x < 524) g_app.active_panel = 3;
        else if (x < 580) g_app.active_panel = 4;
    }
    dd_platform_request_redraw();
}

static void on_mouse_move(int32_t x, int32_t y, int32_t button) {
    (void)button;
    g_app.mouse_x = x;
    g_app.mouse_y = y;
}

static void on_scroll(int32_t dx, int32_t dy) {
    (void)dx;
    g_app.scroll_y += dy;
    if (g_app.scroll_y < 0) g_app.scroll_y = 0;
    dd_platform_request_redraw();
}

static void on_resize(int32_t width, int32_t height) {
    (void)width; (void)height;
    dd_platform_request_redraw();
}

int main(void) {
    memset(&g_app, 0, sizeof(g_app));
    g_app.active_panel = 2; /* Showcase TASKS/Kanban */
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
int dd_platform_run_app(const char *title, int32_t width, int32_t height, const DDCallbacks *cbs) {
    (void)title;
    if (!cbs || !cbs->on_draw) return 1;
    cbs->on_draw(&g_blit_called, width, height);
    if (g_blit_called != 1) return 1;
    uint8_t r0 = g_app.fb[(475 * DIT_WIN_W + 260) * 3 + 0];
    uint8_t g0 = g_app.fb[(475 * DIT_WIN_W + 260) * 3 + 1];
    uint8_t b0 = g_app.fb[(475 * DIT_WIN_W + 260) * 3 + 2];
    /* Switch to MERGE panel (4) and re-render; pixel (260,475) must change */
    if (cbs->on_key) cbs->on_key('4', 0);
    g_blit_called = 0;
    cbs->on_draw(&g_blit_called, width, height);
    if (g_blit_called != 1) return 1;
    uint8_t r1 = g_app.fb[(475 * DIT_WIN_W + 260) * 3 + 0];
    uint8_t g1 = g_app.fb[(475 * DIT_WIN_W + 260) * 3 + 1];
    uint8_t b1 = g_app.fb[(475 * DIT_WIN_W + 260) * 3 + 2];
    if (r0 == r1 && g0 == g1 && b0 == b1) return 2;
    /* Also verify tab click switches active_tab cleanly */
    if (cbs->on_mouse_down) cbs->on_mouse_down(400, 40, 1);
    return (g_app.active_tab == 1) ? 0 : 3;
}
void dd_platform_request_redraw(void) {}
int dd_blit_rgb24(void *ctx, const uint8_t *rgb24, int32_t width, int32_t height) {
    if (!ctx || !rgb24 || width != DIT_WIN_W || height != DIT_WIN_H) return -1;
    /* Verify pixel (0,0) titlebar background is non-zero (#323233) */
    if (rgb24[0] == 0x32 && rgb24[1] == 0x32 && rgb24[2] == 0x33) {
        *(int *)ctx = 1;
        return 0;
    }
    return -1;
}
#endif
