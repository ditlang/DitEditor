/* DitEditor / desktop/cli_main.c
 * Cross-platform native C host linked directly to the pure-Dit editor engine (dit_engine.o).
 * Compiles and runs identically on Linux, Windows, and macOS with zero external dependencies.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../src/dit_engine.h"
#include "lsp_client.h"
#include "pty_shell.h"
#include "platform_tui.h"
#include "tui_main.h"
#include "dit_refactor.h"
#include "dit_tools.h"
#include "dit_git_prof.h"
#include "dit_ai_edit.h"
#include "dit_ai_agent.h"

static void run_engine_self_test(void) {
    int ok = 1;

    /* Buffer + lines */
    int32_t buf = dit_f10(64);
    dit_f15(buf, 'f');
    dit_f15(buf, '0');
    dit_f15(buf, '\n');
    dit_f15(buf, 'H');
    dit_f15(buf, 'i');
    if (dit_f14(buf) != 5 || dit_f20(buf) != 2) ok = 0;

    /* Emmet & linked editing */
    if (!dit_f150('a') || !dit_f151('>') || dit_f152('.') != 1 || dit_f152('#') != 2) ok = 0;
    if (!dit_f153(42, 42) || dit_f153(42, 99) || dit_f153(0, 0)) ok = 0;
    if (dit_f154(0) != 1 || dit_f154(500) != 100 || dit_f154(5) != 5) ok = 0;

    /* Debugger: normal, logpoint, hit-count */
    int32_t dbg = dit_f155(8);
    dit_f158(dbg, 10, 0, 1); /* normal bp line 10 */
    dit_f158(dbg, 20, 2, 1); /* logpoint line 20 */
    dit_f158(dbg, 30, 3, 2); /* hit-count bp line 30, target 2 */
    if (dit_f161(dbg) != 3) ok = 0;
    if (dit_f160(dbg, 10) != 1) ok = 0; /* pause */
    if (dit_f160(dbg, 20) != 2) ok = 0; /* logpoint */
    if (dit_f160(dbg, 30) != 0) ok = 0; /* 1st hit < 2 */
    if (dit_f160(dbg, 30) != 1) ok = 0; /* 2nd hit == 2 -> pause */
    dit_f162(dbg, 11);
    if (dit_f156(dbg) != 3) ok = 0;

    /* Tasks & problem matcher */
    int32_t tr = dit_f163();
    dit_f165(tr, 1); /* error */
    dit_f165(tr, 2); /* warning */
    if (dit_f166(tr) != 1 || dit_f167(tr) != 1) ok = 0;
    if (dit_f164(tr, 0) != 1 || dit_f164(tr, 1) != 0) ok = 0;

    /* 3-way merge conflict detection & resolution */
    if (dit_f168('<', '<', '<', '<') != 1) ok = 0;
    if (dit_f168('=', '=', '=', '=') != 2) ok = 0;
    if (dit_f168('>', '>', '>', '>') != 3) ok = 0;
    if (dit_f168('a', 'b', 'c', 'd') != 0) ok = 0;
    if (dit_f169(3, 1) != 2 || dit_f172(3, 3) != 1 || dit_f172(3, 2) != 0) ok = 0;
    if (!dit_f170(0) || dit_f170(1) || !dit_f170(2)) ok = 0;
    if (dit_f171(0) || !dit_f171(1) || !dit_f171(2)) ok = 0;

    /* Notebooks */
    int32_t nb = dit_f173(8);
    int32_t c0 = dit_f174(nb, 0); /* code */
    int32_t c1 = dit_f174(nb, 1); /* markdown */
    if (dit_f175(nb) != 2) ok = 0;
    if (dit_f176(nb, c0) != 1 || dit_f177(nb, c0) != 1) ok = 0;
    if (dit_f176(nb, c1) != -1) ok = 0;

    /* AI ghost text & chat/agent turns */
    int32_t ai = dit_f178();
    dit_f179(ai, 5, 12);
    if (dit_f180(ai) != 12 || dit_f180(ai) != 0) ok = 0;
    if (dit_f182(ai, 2) != 1) ok = 0;

    /* Remote workspace & trust */
    int32_t rm = dit_f183();
    if (!dit_f186(rm)) ok = 0;
    dit_f184(rm, 1, 1); /* SSH connected */
    dit_f185(rm, 0);    /* untrusted */
    if (dit_f186(rm) != 0) ok = 0;
    dit_f185(rm, 1);
    if (dit_f186(rm) != 1) ok = 0;

    /* Kanban board (TODO=0 -> IN PROGRESS=1 -> DONE=2 -> TODO=0) */
    int32_t kb = dit_f187(16);
    int32_t k0 = dit_f188(kb, 0);
    if (k0 != 0) ok = 0;
    if (dit_f189(kb, k0) != 1) ok = 0;
    if (dit_f189(kb, k0) != 2) ok = 0;
    if (dit_f189(kb, k0) != 0) ok = 0;
    if (dit_f189(kb, 99) != -1) ok = 0;

    /* UTF-8 & EOL (src/utf8.dt) */
    if (dit_f210('A') != 1 || dit_f210(0xC3) != 2 || dit_f210(0xE2) != 3 || dit_f210(0xF0) != 4) ok = 0;
    if (!dit_f211(0x80) || dit_f211('A')) ok = 0;
    if (!dit_f212(13, 10) || dit_f212(10, 10)) ok = 0;
    if (dit_f213(0) != 1 || dit_f213(1) != 0) ok = 0;
    if (!dit_f214(0x4E2D) || dit_f214('A')) ok = 0;

    /* Session & Hot Exit (src/session.dt) */
    int32_t sess = dit_f215();
    if (dit_f216(sess, 4, 2) != 2) ok = 0;
    if (dit_f217(sess, 1) != 1 || dit_f218(sess) != 1) ok = 0;
    if (dit_f217(sess, 0) != 0) ok = 0;

    /* File Watcher (src/watcher.dt) */
    int32_t wt = dit_f219(100, 50);
    if (dit_f220(wt, 100, 50) != 0) ok = 0;
    if (dit_f220(wt, 101, 50) != 1) ok = 0;
    if (dit_f221(wt, 101, 50) != 1 || dit_f222(wt) != 1) ok = 0;

    /* Extended Fuzzy Search (src/search_ext.dt) */
    if (!dit_f223('A', 'a') || dit_f223('a', 'b')) ok = 0;
    if (!dit_f224('/') || !dit_f224('\\') || dit_f224('a')) ok = 0;
    if (!dit_f225(1, 0) || dit_f225(0, 0)) ok = 0;
    if (dit_f226(5, 1, 1) != 8 || dit_f226(5, 1, 0) != 6 || dit_f226(5, 0, 1) != 5) ok = 0;

    /* LSP / DAP / PTY / Collab / A11y (f227..f246) */
    int32_t lsp = dit_f227();
    if (dit_f228(lsp, 2) != 2 || dit_f229(lsp) != 1 || dit_f230(lsp, 3) != 3) ok = 0;
    int32_t dap = dit_f231();
    if (dit_f232(dap, 2, 4) != 2 || dit_f233(dap, 5) != 5 || dit_f234(dap) != 1) ok = 0;
    int32_t pty = dit_f235();
    if (dit_f236(pty, 0) != 1 || dit_f237(pty, 1) != 1 || dit_f238(pty) != 2) ok = 0;
    int32_t col = dit_f239();
    if (dit_f242(col) != 0) ok = 0;
    if (dit_f240(col, 1, 3) != 3 || dit_f241(col) != 1 || dit_f242(col) != 1) ok = 0;
    int32_t a11y = dit_f243();
    if (dit_f244(a11y, 1, 1) != 1 || dit_f245(a11y, 1) != 1 || dit_f245(a11y, 9) != 2) ok = 0;
    if (dit_f246(a11y, 3) != 1 || dit_f246(a11y, 3) != 2 || dit_f246(a11y, 3) != 0) ok = 0;

    /* Cross-platform C99 helpers (lsp_client, pty_shell, platform_tui) */
    char frame[128];
    int fn = dit_lsp_format_frame("{\"id\":1}", frame, (int)sizeof(frame));
    if (fn <= 0 || dit_lsp_parse_content_length(frame) != 8) ok = 0;
    if (dit_pty_has_posix_pty() < 0 || dit_tui_supports_ansi() < 0) ok = 0;

    /* TUI file loader + watcher + ANSI status line */
    int32_t tbuf = 0, twatch = 0, tsess = 0;
    if (dit_tui_load_file_to_buf("SPEC.md", &tbuf, &twatch, &tsess) > 0) {
        if (dit_tui_check_reload("SPEC.md", twatch) != 0) ok = 0;
        char status[256];
        if (dit_tui_render_status("SPEC.md", tbuf, tsess, status, (int)sizeof(status)) <= 0) ok = 0;
    }

    /* JetBrains suite: Refactor/SSR/Auto-Import/Postfix (dit_refactor) */
    char dit_out[512];
    int32_t dead_lines[4];
    if (dit_dead_code_scan("return 1;\nint x = 2;\n}\n", dead_lines, 4) != 1 || dead_lines[0] != 2) ok = 0;
    if (dit_ssr_replace("foo(a+1)", "foo($X$)", "bar($X$, 0)", dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    if (dit_find_missing_import("printf(\"hi\");", dit_out, (int32_t)sizeof(dit_out)) != 1) ok = 0;
    if (dit_postfix_expand("val.ret", dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;

    /* SQL/HTTP/Coverage (dit_tools) */
    if (dit_sql_schema_diff("id\nname\n", "id\nname\nemail\n", dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    DitHttpReq req;
    if (dit_http_parse("GET {{HOST}}/ping\n", "HOST=http://localhost:8080\n", &req) != 0) ok = 0;
    if (dit_http_format_curl(&req, dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    uint8_t cov[4] = {0};
    dit_cov_record(cov, 4, 1, 1);
    dit_cov_record(cov, 4, 2, 0);
    if (dit_cov_percent(cov, 2) != 50) ok = 0;

    /* Advanced Git & Profiler (dit_git_prof) */
    if (dit_git_shelve_count("stash@{0}: wip\nstash@{1}: fix\n") != 2) ok = 0;
    if (dit_git_3way_merge("a\nb\n", "a\nc\n", "a\nb\n", dit_out, (int32_t)sizeof(dit_out)) != 0) ok = 0;
    if (dit_git_cherry_pick_cmd("abcdef1", dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    DitProfFrame frames[4];
    int32_t fcnt = 0;
    dit_prof_record(frames, &fcnt, 4, "render", 12, 2048);
    if (dit_prof_total_alloc(frames, fcnt) != 2048) ok = 0;
    if (dit_prof_render_flame(frames, fcnt, 20, dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;

    /* AI-native editor suite: Next-Edit, Inline Diff, Checkpoints, Mentions, Auto-Fix (dit_ai_edit) */
    int32_t tline = 0;
    if (dit_ai_predict_next_edit("int main() {\n// TODO: impl\n}\n", 1, &tline, dit_out, (int32_t)sizeof(dit_out)) != 1 || tline != 2) ok = 0;
    if (dit_ai_inline_diff("a\nb\n", "a\nc\n", dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    if (dit_ai_apply_hunk("old", "new", 1, dit_out, (int32_t)sizeof(dit_out)) != 3 || strcmp(dit_out, "new") != 0) ok = 0;
    DitCheckpointRing ckpt;
    dit_ckpt_init(&ckpt);
    if (dit_ckpt_save(&ckpt, "turn1", "hello") != 1) ok = 0;
    if (dit_ckpt_restore(&ckpt, 0, dit_out, (int32_t)sizeof(dit_out)) != 5 || strcmp(dit_out, "hello") != 0) ok = 0;
    if ((dit_ai_parse_mentions("check @file and @codebase") & (DIT_MENTION_FILE | DIT_MENTION_CODEBASE)) != (DIT_MENTION_FILE | DIT_MENTION_CODEBASE)) ok = 0;
    if (dit_ai_terminal_autofix_prompt("ok\nerror: missing ;\n", dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;

    /* RAG, Multi-file Composer & MCP (dit_ai_agent) */
    DitRagIndex rag;
    dit_rag_init(&rag);
    dit_rag_add_doc(&rag, "src/buffer.dt", "gap buffer insert delete");
    dit_rag_add_doc(&rag, "src/ai.dt", "ghost text suggest accept");
    int32_t hits[2];
    if (dit_rag_query(&rag, "buffer", hits, 2) < 1 || hits[0] != 0) ok = 0;
    DitComposerPlan plan;
    dit_composer_init(&plan);
    int32_t s0 = dit_composer_add_step(&plan, "src/buffer.dt", "optimize gap");
    dit_composer_mark_step(&plan, s0, 2);
    if (dit_composer_summary(&plan, dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    if (dit_mcp_tools_list_req(1, dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    if (dit_mcp_tools_call_req(2, "echo", "{\"text\":\"hi\"}", dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;
    if (dit_mcp_dispatch_builtin("version", NULL, dit_out, (int32_t)sizeof(dit_out)) <= 0) ok = 0;

    /* Pure-Dit test_runner (f197..f199), composer (f203..f206), checkpoint (f207..f209) */
    int32_t dtr = dit_f197();
    if (dit_f198(dtr, 1) != 0) ok = 0;
    if (dit_f198(dtr, 0) != 1) ok = 0;
    if (dit_f199(dtr) != 1) ok = 0;

    int32_t dcp = dit_f203(4);
    int32_t ds0 = dit_f204(dcp);
    int32_t ds1 = dit_f204(dcp);
    if (ds0 != 0 || ds1 != 1 || dit_f206(dcp) != 2) ok = 0;
    if (dit_f205(dcp, ds0, 2) != 2 || dit_f205(dcp, ds1, 3) != 3) ok = 0;
    if (dit_f205(dcp, 99, 1) != -1) ok = 0;

    int32_t dck = dit_f207(3);
    if (dit_f208(dck, 128) != 1 || dit_f208(dck, 256) != 2) ok = 0;
    if (dit_f209(dck, 0) != 128 || dit_f209(dck, 1) != 256 || dit_f209(dck, 5) != -1) ok = 0;

    /* Pure-Dit coverage (f247..f250) and profiler (f251..f255) */
    int32_t dcov = dit_f247(8);
    if (dit_f248(dcov, 1, 1) != 2 || dit_f248(dcov, 2, 0) != 1) ok = 0;
    if (dit_f248(dcov, 99, 1) != -1) ok = 0;
    if (dit_f250(dcov) != 1 || dit_f249(dcov) != 50) ok = 0;

    int32_t dpf = dit_f251(4);
    if (dit_f252(dpf, 12, 2048) != 0 || dit_f252(dpf, 8, 1024) != 1) ok = 0;
    if (dit_f254(dpf) != 20 || dit_f253(dpf) != 3072) ok = 0;
    if (dit_f255(0, 20) != 0 || dit_f255(10, 20) != 10 || dit_f255(50, 20) != 20) ok = 0;

    printf("DitEditor cross-platform engine self-test: %s\n", ok ? "PASS" : "FAIL");
}

int main(int argc, char **argv) {
    const char *platform =
#if defined(_WIN32)
        "windows";
#elif defined(__APPLE__)
        "macos";
#elif defined(__linux__)
        "linux";
#else
        "unknown";
#endif

    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        printf("diteditor-cli 0.4.0 (%s)\n", platform);
        return 0;
    }

    printf("DitEditor CLI Host (%s) — pure-Dit engine linked via dit_engine.h\n", platform);
    printf("Modules: buffer, lines, cursor, undo, syntax, search, theme, command,\n");
    printf("         tabs, layout, diag, palette, fold, brackets,\n");
    printf("         emmet, debug, tasks, merge, notebook, ai, remote\n");
    run_engine_self_test();
    return 0;
}
