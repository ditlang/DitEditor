/* DitEditor / src/dit_engine.h
 * Cross-platform C-ABI header for the pure-Dit editor engine (src/engine.dt).
 * Works on Linux (x86_64/arm64), macOS (arm64/x86_64), and Windows (x86_64).
 */
#ifndef DIT_EDITOR_ENGINE_H
#define DIT_EDITOR_ENGINE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Buffer (src/buffer.dt: f10..f19) */
int32_t dit_f10(int32_t cap);
int32_t dit_f11(int32_t buf);
int32_t dit_f12(int32_t buf);
int32_t dit_f13(int32_t buf);
int32_t dit_f14(int32_t buf);
int32_t dit_f15(int32_t buf, int32_t ch);
int32_t dit_f16(int32_t buf);
int32_t dit_f17(int32_t buf);
int32_t dit_f18(int32_t buf);
int32_t dit_f19(int32_t buf, int32_t pos);

/* Lines (src/lines.dt: f20..f27) */
int32_t dit_f20(int32_t buf);
int32_t dit_f21(int32_t buf, int32_t line);
int32_t dit_f22(int32_t buf, int32_t line);
int32_t dit_f23(int32_t buf, int32_t line);
int32_t dit_f24(int32_t buf);
int32_t dit_f25(int32_t buf);
int32_t dit_f26(int32_t buf, int32_t pos);
int32_t dit_f27(int32_t buf, int32_t line);

/* Cursor & Viewport (src/cursor.dt: f30..f39) */
int32_t dit_f30(void);
int32_t dit_f31(int32_t sel, int32_t anchor, int32_t head);
int32_t dit_f32(int32_t sel);
int32_t dit_f33(int32_t sel);
int32_t dit_f34(int32_t sel);
int32_t dit_f35(int32_t sel);
int32_t dit_f36(int32_t sel);
int32_t dit_f37(int32_t h, int32_t w);
int32_t dit_f38(int32_t vp, int32_t line);
int32_t dit_f39(int32_t vp, int32_t line);

/* Undo / Redo (src/undo.dt: f40..f47) */
int32_t dit_f40(int32_t cap);

/* Syntax & Theme (src/syntax.dt: f58..f59, src/theme.dt: f70..f76) */
int32_t dit_f58(int32_t ch);
int32_t dit_f59(int32_t kind);
int32_t dit_f70(int32_t mode);
int32_t dit_f71(int32_t mode);
int32_t dit_f72(int32_t mode);
int32_t dit_f73(int32_t mode);
int32_t dit_f74(int32_t mode);
int32_t dit_f75(int32_t mode);
int32_t dit_f76(int32_t mode);

/* Editor command dispatcher (src/command.dt: f80..f87) */
int32_t dit_f80(int32_t buf, int32_t hist, int32_t sel, int32_t vp);
int32_t dit_f81(int32_t ed);
int32_t dit_f82(int32_t ed);
int32_t dit_f83(int32_t ed);
int32_t dit_f86(int32_t ed);
int32_t dit_f87(int32_t ed, int32_t cmd, int32_t arg);

/* Multi-tab manager (src/tabs.dt: f100..f108) */
int32_t dit_f100(int32_t cap);
int32_t dit_f101(int32_t tm);
int32_t dit_f102(int32_t tm);
int32_t dit_f103(int32_t tm, int32_t ed);
int32_t dit_f106(int32_t tm, int32_t idx);
int32_t dit_f107(int32_t tm);
int32_t dit_f108(int32_t tm, int32_t idx);

/* Layout & Diagnostics (src/layout.dt: f110..f117, src/diag.dt: f121..f124) */
int32_t dit_f110(int32_t w, int32_t h, int32_t sw);
int32_t dit_f111(int32_t geo, int32_t mode);
int32_t dit_f115(int32_t geo, int32_t sidebar_open);
int32_t dit_f121(int32_t buf);
int32_t dit_f122(int32_t buf);
int32_t dit_f123(int32_t buf);
int32_t dit_f124(int32_t buf);

/* Command Palette (src/palette.dt: f140..f147) */
int32_t dit_f140(int32_t count);
int32_t dit_f141(int32_t pal);
int32_t dit_f142(int32_t pal);
int32_t dit_f143(int32_t pal);
int32_t dit_f144(int32_t pal);
int32_t dit_f145(int32_t pal);
int32_t dit_f147(int32_t pal, int32_t ed);

/* Emmet & Linked Editing (src/emmet.dt: f150..f154) */
int32_t dit_f150(int32_t ch);
int32_t dit_f151(int32_t ch);
int32_t dit_f152(int32_t ch);
int32_t dit_f153(int32_t open_hash, int32_t close_hash);
int32_t dit_f154(int32_t count);

/* Debugger (src/debug.dt: f155..f162) */
int32_t dit_f155(int32_t cap);
int32_t dit_f156(int32_t dbg);
int32_t dit_f157(int32_t dbg, int32_t state);
int32_t dit_f158(int32_t dbg, int32_t line, int32_t kind, int32_t target_hits);
int32_t dit_f159(int32_t dbg, int32_t line);
int32_t dit_f160(int32_t dbg, int32_t line);
int32_t dit_f161(int32_t dbg);
int32_t dit_f162(int32_t dbg, int32_t line);

/* Tasks & Problem Matcher (src/tasks.dt: f163..f167) */
int32_t dit_f163(void);
int32_t dit_f164(int32_t tr, int32_t exit_code);
int32_t dit_f165(int32_t tr, int32_t severity);
int32_t dit_f166(int32_t tr);
int32_t dit_f167(int32_t tr);

/* 3-Way Merge (src/merge.dt: f168..f172) */
int32_t dit_f168(int32_t c0, int32_t c1, int32_t c2, int32_t c3);
int32_t dit_f169(int32_t total, int32_t resolved);
int32_t dit_f170(int32_t choice);
int32_t dit_f171(int32_t choice);
int32_t dit_f172(int32_t total, int32_t resolved);

/* Notebooks (src/notebook.dt: f173..f177) */
int32_t dit_f173(int32_t cap);
int32_t dit_f174(int32_t nb, int32_t kind);
int32_t dit_f175(int32_t nb);
int32_t dit_f176(int32_t nb, int32_t idx);
int32_t dit_f177(int32_t nb, int32_t idx);

/* AI Ghost Text & Chat/Agent (src/ai.dt: f178..f182) */
int32_t dit_f178(void);
int32_t dit_f179(int32_t ai, int32_t offset, int32_t len);
int32_t dit_f180(int32_t ai);
int32_t dit_f181(int32_t ai);
int32_t dit_f182(int32_t ai, int32_t mode);

/* Remote Workspace (src/remote.dt: f183..f186) */
int32_t dit_f183(void);
int32_t dit_f184(int32_t rm, int32_t mode, int32_t connected);
int32_t dit_f185(int32_t rm, int32_t trusted);
int32_t dit_f186(int32_t rm);

/* Kanban Board (src/kanban.dt: f187..f189) */
int32_t dit_f187(int32_t cap);
int32_t dit_f188(int32_t kb, int32_t col);
int32_t dit_f189(int32_t kb, int32_t idx);

/* Folding & Bracket Colorization (src/fold.dt: f190..f193, src/brackets.dt: f194..f196) */
int32_t dit_f190(int32_t max_lines);
int32_t dit_f191(int32_t fold, int32_t line);
int32_t dit_f192(int32_t fold, int32_t line);
int32_t dit_f193(int32_t ch0, int32_t ch1);
int32_t dit_f194(int32_t ch);
int32_t dit_f195(int32_t ch);
int32_t dit_f196(int32_t depth);

/* UTF-8 & EOL (src/utf8.dt: f210..f214) */
int32_t dit_f210(int32_t lead_byte);
int32_t dit_f211(int32_t b);
int32_t dit_f212(int32_t c0, int32_t c1);
int32_t dit_f213(int32_t mode);
int32_t dit_f214(int32_t codepoint);

/* Session & Hot Exit (src/session.dt: f215..f218) */
int32_t dit_f215(void);
int32_t dit_f216(int32_t s, int32_t tabs, int32_t active);
int32_t dit_f217(int32_t s, int32_t dirty);
int32_t dit_f218(int32_t s);

/* File Watcher (src/watcher.dt: f219..f222) */
int32_t dit_f219(int32_t mtime, int32_t size);
int32_t dit_f220(int32_t w, int32_t new_mtime, int32_t new_size);
int32_t dit_f221(int32_t w, int32_t new_mtime, int32_t new_size);
int32_t dit_f222(int32_t w);

/* Extended Fuzzy Search (src/search_ext.dt: f223..f226) */
int32_t dit_f223(int32_t c1, int32_t c2);
int32_t dit_f224(int32_t ch);
int32_t dit_f225(int32_t is_dot, int32_t is_ignored);
int32_t dit_f226(int32_t prev_score, int32_t matched, int32_t is_start);

/* LSP Client State (src/lsp.dt: f227..f230) */
int32_t dit_f227(void);
int32_t dit_f228(int32_t p, int32_t state);
int32_t dit_f229(int32_t p);
int32_t dit_f230(int32_t p, int32_t count);

/* DAP Debugger State (src/dap.dt: f231..f234) */
int32_t dit_f231(void);
int32_t dit_f232(int32_t p, int32_t state, int32_t depth);
int32_t dit_f233(int32_t p, int32_t count);
int32_t dit_f234(int32_t p);

/* PTY Shell Integration (src/pty.dt: f235..f238) */
int32_t dit_f235(void);
int32_t dit_f236(int32_t p, int32_t exit_code);
int32_t dit_f237(int32_t p, int32_t on);
int32_t dit_f238(int32_t p);

/* Collaboration / Live Share (src/collab.dt: f239..f242) */
int32_t dit_f239(void);
int32_t dit_f240(int32_t p, int32_t role, int32_t peers);
int32_t dit_f241(int32_t p);
int32_t dit_f242(int32_t p);

/* Accessibility & i18n (src/a11y.dt: f243..f246) */
int32_t dit_f243(void);
int32_t dit_f244(int32_t p, int32_t sr, int32_t hc);
int32_t dit_f245(int32_t p, int32_t locale);
int32_t dit_f246(int32_t p, int32_t max_items);

/* Test Runner Aggregator (src/test_runner.dt: f197..f199) */
int32_t dit_f197(void);
int32_t dit_f198(int32_t tr, int32_t ok);
int32_t dit_f199(int32_t tr);

/* Multi-File AI Composer Plan (src/composer.dt: f203..f206) */
int32_t dit_f203(int32_t cap);
int32_t dit_f204(int32_t cp);
int32_t dit_f205(int32_t cp, int32_t idx, int32_t status);
int32_t dit_f206(int32_t cp);

/* Checkpoint Ring Metadata (src/checkpoint.dt: f207..f209) */
int32_t dit_f207(int32_t cap);
int32_t dit_f208(int32_t ck, int32_t len);
int32_t dit_f209(int32_t ck, int32_t idx);

/* Line Coverage Tracker (src/coverage.dt: f247..f250) */
int32_t dit_f247(int32_t max_lines);
int32_t dit_f248(int32_t cov, int32_t line, int32_t hit);
int32_t dit_f249(int32_t cov);
int32_t dit_f250(int32_t cov);

/* CPU Profiler & Memory Tracker (src/profiler.dt: f251..f255) */
int32_t dit_f251(int32_t cap);
int32_t dit_f252(int32_t pf, int32_t ms, int32_t alloc);
int32_t dit_f253(int32_t pf);
int32_t dit_f254(int32_t pf);
int32_t dit_f255(int32_t ms, int32_t max_ms);

#ifdef __cplusplus
}
#endif

#endif /* DIT_EDITOR_ENGINE_H */
