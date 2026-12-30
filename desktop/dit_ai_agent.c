#include "dit_ai_agent.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* ============================================================================
 * Internal helpers
 * ============================================================================ */

static void dit_str_copy_trunc(char *dst, size_t dst_cap, const char *src) {
    size_t len;
    if (!dst || dst_cap == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    len = strlen(src);
    if (len >= dst_cap) {
        len = dst_cap - 1;
    }
    if (len > 0) {
        memcpy(dst, src, len);
    }
    dst[len] = '\0';
}

static int dit_is_token_char(unsigned char c) {
    return isalnum(c) || c == '_';
}

static int dit_token_eq_ci(const char *a, size_t alen, const char *b, size_t blen) {
    size_t i;
    if (alen != blen) {
        return 0;
    }
    for (i = 0; i < alen; ++i) {
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) {
            return 0;
        }
    }
    return 1;
}

static int32_t dit_count_token_matches(const char *text,
                                       const char *tok,
                                       size_t tok_len) {
    const char *p = text;
    int32_t matches = 0;
    if (!text || !tok || tok_len == 0) {
        return 0;
    }
    while (*p != '\0') {
        const char *start;
        size_t len;
        while (*p != '\0' && !dit_is_token_char((unsigned char)*p)) {
            ++p;
        }
        if (*p == '\0') {
            break;
        }
        start = p;
        while (*p != '\0' && dit_is_token_char((unsigned char)*p)) {
            ++p;
        }
        len = (size_t)(p - start);
        if (dit_token_eq_ci(start, len, tok, tok_len)) {
            ++matches;
        }
    }
    return matches;
}

static int32_t dit_buf_append(char *out,
                              int32_t out_cap,
                              int32_t *pos,
                              const char *str,
                              size_t len) {
    if (!out || !pos || out_cap <= 0 || *pos < 0) {
        return -1;
    }
    if ((size_t)(out_cap - *pos) <= len) {
        return -1;
    }
    if (len > 0) {
        memcpy(out + *pos, str, len);
        *pos += (int32_t)len;
    }
    out[*pos] = '\0';
    return 0;
}

static int32_t dit_buf_append_json_escaped(char *out,
                                           int32_t out_cap,
                                           int32_t *pos,
                                           const char *src) {
    static const char hex[] = "0123456789abcdef";
    const unsigned char *p = (const unsigned char *)src;
    if (!src) {
        return 0;
    }
    while (*p != '\0') {
        unsigned char c = *p++;
        if (c == '"') {
            if (dit_buf_append(out, out_cap, pos, "\\\"", 2) != 0) {
                return -1;
            }
        } else if (c == '\\') {
            if (dit_buf_append(out, out_cap, pos, "\\\\", 2) != 0) {
                return -1;
            }
        } else if (c == '\b') {
            if (dit_buf_append(out, out_cap, pos, "\\b", 2) != 0) {
                return -1;
            }
        } else if (c == '\f') {
            if (dit_buf_append(out, out_cap, pos, "\\f", 2) != 0) {
                return -1;
            }
        } else if (c == '\n') {
            if (dit_buf_append(out, out_cap, pos, "\\n", 2) != 0) {
                return -1;
            }
        } else if (c == '\r') {
            if (dit_buf_append(out, out_cap, pos, "\\r", 2) != 0) {
                return -1;
            }
        } else if (c == '\t') {
            if (dit_buf_append(out, out_cap, pos, "\\t", 2) != 0) {
                return -1;
            }
        } else if (c < 0x20u) {
            char esc[6];
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            esc[4] = hex[(c >> 4) & 0x0Fu];
            esc[5] = hex[c & 0x0Fu];
            if (dit_buf_append(out, out_cap, pos, esc, 6) != 0) {
                return -1;
            }
        } else {
            char ch = (char)c;
            if (dit_buf_append(out, out_cap, pos, &ch, 1) != 0) {
                return -1;
            }
        }
    }
    return 0;
}

/* ============================================================================
 * 1. Codebase Indexing / Semantic RAG (@codebase)
 * ============================================================================ */

void dit_rag_init(DitRagIndex *idx) {
    if (!idx) {
        return;
    }
    memset(idx, 0, sizeof(*idx));
}

int32_t dit_rag_add_doc(DitRagIndex *idx, const char *path, const char *content) {
    int32_t slot;
    if (!idx || !path || !content) {
        return -1;
    }
    if (idx->count < 0 || idx->count >= DIT_RAG_MAX_DOCS) {
        return -1;
    }
    slot = idx->count;
    dit_str_copy_trunc(idx->docs[slot].path, sizeof(idx->docs[slot].path), path);
    dit_str_copy_trunc(idx->docs[slot].content, sizeof(idx->docs[slot].content), content);
    idx->docs[slot].active = 1;
    idx->count++;
    return slot;
}

typedef struct {
    int32_t index;
    int32_t score;
} DitRagScoredDoc;

int32_t dit_rag_query(const DitRagIndex *idx,
                      const char *query,
                      int32_t *out_indices,
                      int32_t max_results) {
    DitRagScoredDoc scored[DIT_RAG_MAX_DOCS];
    int32_t scored_count = 0;
    int32_t doc_limit;
    int32_t i;
    int32_t j;
    int32_t written;

    if (!idx || !query || !out_indices || max_results <= 0) {
        return 0;
    }

    doc_limit = idx->count;
    if (doc_limit < 0) {
        return 0;
    }
    if (doc_limit > DIT_RAG_MAX_DOCS) {
        doc_limit = DIT_RAG_MAX_DOCS;
    }

    for (i = 0; i < doc_limit; ++i) {
        const DitRagDoc *doc = &idx->docs[i];
        const char *q = query;
        int32_t score = 0;

        if (!doc->active) {
            continue;
        }

        while (*q != '\0') {
            const char *tok_start;
            size_t tok_len;
            const char *prev;
            int seen = 0;
            int32_t path_hits;
            int32_t content_hits;

            while (*q != '\0' && !dit_is_token_char((unsigned char)*q)) {
                ++q;
            }
            if (*q == '\0') {
                break;
            }
            tok_start = q;
            while (*q != '\0' && dit_is_token_char((unsigned char)*q)) {
                ++q;
            }
            tok_len = (size_t)(q - tok_start);

            /* Deduplicate query tokens so repeated terms don't skew scoring. */
            prev = query;
            while (prev < tok_start) {
                const char *ps;
                size_t pl;
                while (prev < tok_start && !dit_is_token_char((unsigned char)*prev)) {
                    ++prev;
                }
                if (prev >= tok_start) {
                    break;
                }
                ps = prev;
                while (prev < tok_start && dit_is_token_char((unsigned char)*prev)) {
                    ++prev;
                }
                pl = (size_t)(prev - ps);
                if (dit_token_eq_ci(ps, pl, tok_start, tok_len)) {
                    seen = 1;
                    break;
                }
            }
            if (seen) {
                continue;
            }

            path_hits = dit_count_token_matches(doc->path, tok_start, tok_len);
            content_hits = dit_count_token_matches(doc->content, tok_start, tok_len);
            if (path_hits > 0) {
                score += path_hits * 3;
            }
            if (content_hits > 0) {
                score += content_hits;
            }
        }

        if (score > 0) {
            scored[scored_count].index = i;
            scored[scored_count].score = score;
            scored_count++;
        }
    }

    /* Stable insertion sort descending by score (ties keep lower index first). */
    for (i = 1; i < scored_count; ++i) {
        DitRagScoredDoc key = scored[i];
        j = i - 1;
        while (j >= 0 && scored[j].score < key.score) {
            scored[j + 1] = scored[j];
            --j;
        }
        scored[j + 1] = key;
    }

    written = scored_count < max_results ? scored_count : max_results;
    for (i = 0; i < written; ++i) {
        out_indices[i] = scored[i].index;
    }
    return written;
}

/* ============================================================================
 * 2. Multi-File Agent / Composer
 * ============================================================================ */

void dit_composer_init(DitComposerPlan *plan) {
    if (!plan) {
        return;
    }
    memset(plan, 0, sizeof(*plan));
}

int32_t dit_composer_add_step(DitComposerPlan *plan,
                              const char *file,
                              const char *action) {
    int32_t slot;
    if (!plan || !file || !action) {
        return -1;
    }
    if (plan->count < 0 || plan->count >= DIT_COMPOSER_MAX_STEPS) {
        return -1;
    }
    slot = plan->count;
    dit_str_copy_trunc(plan->steps[slot].file, sizeof(plan->steps[slot].file), file);
    dit_str_copy_trunc(plan->steps[slot].action, sizeof(plan->steps[slot].action), action);
    plan->steps[slot].status = 0;
    plan->count++;
    return slot;
}

int32_t dit_composer_mark_step(DitComposerPlan *plan,
                               int32_t idx,
                               int32_t status) {
    if (!plan || idx < 0 || idx >= plan->count || idx >= DIT_COMPOSER_MAX_STEPS) {
        return -1;
    }
    if (status < 0 || status > 3) {
        return -1;
    }
    plan->steps[idx].status = status;
    return 0;
}

int32_t dit_composer_summary(const DitComposerPlan *plan,
                             char *out,
                             int32_t out_cap) {
    int32_t pos = 0;
    int32_t count;
    int32_t i;
    int32_t n_pend = 0;
    int32_t n_done = 0;
    int32_t n_pass = 0;
    int32_t n_fail = 0;
    int32_t n;

    if (!plan || !out || out_cap <= 0) {
        return -1;
    }
    count = plan->count;
    if (count < 0 || count > DIT_COMPOSER_MAX_STEPS) {
        return -1;
    }

    out[0] = '\0';

    for (i = 0; i < count; ++i) {
        const DitComposerStep *step = &plan->steps[i];
        const char *tag = "[PEND]";
        switch (step->status) {
            case 0:
                tag = "[PEND]";
                n_pend++;
                break;
            case 1:
                tag = "[DONE]";
                n_done++;
                break;
            case 2:
                tag = "[PASS]";
                n_pass++;
                break;
            case 3:
                tag = "[FAIL]";
                n_fail++;
                break;
            default:
                tag = "[PEND]";
                n_pend++;
                break;
        }
        n = snprintf(out + pos, (size_t)(out_cap - pos),
                     "%s %s: %s\n", tag, step->file, step->action);
        if (n < 0 || n >= out_cap - pos) {
            return -1;
        }
        pos += n;
    }

    n = snprintf(out + pos, (size_t)(out_cap - pos),
                 "Total: %d | PEND: %d | DONE: %d | PASS: %d | FAIL: %d | Tests: %s\n",
                 (int)count, (int)n_pend, (int)n_done, (int)n_pass, (int)n_fail,
                 plan->tests_passed ? "PASS" : "FAIL");
    if (n < 0 || n >= out_cap - pos) {
        return -1;
    }
    pos += n;
    return pos;
}

/* ============================================================================
 * 3. MCP Tool Loop (JSON-RPC 2.0)
 * ============================================================================ */

int32_t dit_mcp_tools_list_req(int32_t id, char *out, int32_t out_cap) {
    int n;
    if (!out || out_cap <= 0) {
        return -1;
    }
    n = snprintf(out, (size_t)out_cap,
                 "{\"jsonrpc\":\"2.0\",\"id\":%d,\"method\":\"tools/list\",\"params\":{}}",
                 (int)id);
    if (n < 0 || n >= out_cap) {
        return -1;
    }
    return (int32_t)n;
}

int32_t dit_mcp_tools_call_req(int32_t id,
                               const char *tool_name,
                               const char *args_json,
                               char *out,
                               int32_t out_cap) {
    int32_t pos = 0;
    int n;
    const char *args;

    if (!tool_name || !out || out_cap <= 0) {
        return -1;
    }

    args = (args_json && args_json[0] != '\0') ? args_json : "{}";

    n = snprintf(out, (size_t)out_cap,
                 "{\"jsonrpc\":\"2.0\",\"id\":%d,\"method\":\"tools/call\",\"params\":{\"name\":\"",
                 (int)id);
    if (n < 0 || n >= out_cap) {
        return -1;
    }
    pos = (int32_t)n;

    if (dit_buf_append_json_escaped(out, out_cap, &pos, tool_name) != 0) {
        return -1;
    }
    if (dit_buf_append(out, out_cap, &pos, "\",\"arguments\":", 14) != 0) {
        return -1;
    }
    if (dit_buf_append(out, out_cap, &pos, args, strlen(args)) != 0) {
        return -1;
    }
    if (dit_buf_append(out, out_cap, &pos, "}}", 2) != 0) {
        return -1;
    }
    return pos;
}

int32_t dit_mcp_dispatch_builtin(const char *tool_name,
                                 const char *arg,
                                 char *out,
                                 int32_t out_cap) {
    const char *result = NULL;
    size_t len;

    if (!tool_name || !out || out_cap <= 0) {
        return -1;
    }

    if (strcmp(tool_name, "echo") == 0) {
        result = arg ? arg : "";
    } else if (strcmp(tool_name, "version") == 0) {
        result = "DitEditor MCP 0.4.0";
    } else if (strcmp(tool_name, "list_caps") == 0) {
        result = "echo,version,list_caps";
    } else {
        return -1;
    }

    len = strlen(result);
    if (len >= (size_t)out_cap) {
        return -1;
    }
    if (len > 0) {
        memcpy(out, result, len);
    }
    out[len] = '\0';
    return (int32_t)len;
}
