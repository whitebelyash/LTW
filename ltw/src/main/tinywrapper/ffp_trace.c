#include "ffp_internal.h"

/* Set LTW_TRACE_FFP=1 to dump the fixed-function draw path. */
static bool trace_ffp = false;
int trace_draws_left = 0;

bool ffp_trace_on(void) {
    static int cached = -1;
    if (trace_ffp) return true;
    if (cached < 0) cached = env_istrue("LTW_TRACE_FFP") ? 1 : 0;
    if (!cached) return false;
    trace_ffp = true;
    trace_draws_left = 8;
    printf("LTW-FFP: trace enabled\n");
    fflush(stdout);
    return true;
}

/* stdout is fully buffered while the launcher captures it, so a sparse trace
 * would otherwise sit in the buffer and be lost when the process is killed. */
#define FFP_TRACE(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

unsigned long ffp_draw_count = 0;
int trace_nocolor_left = 20;
int trace_lit_left = 20;
static const char* ffp_err_where = "";
/* Set by whichever entry point is drawing, so the trace can tell the array,
 * indexed and immediate paths apart. */
GLenum ffp_entry_mode = 0;
GLsizei ffp_entry_count = 0;
const char* ffp_entry = "?";
static GLenum ffp_err_last = GL_NO_ERROR;

/* Reports real driver errors, which the LIBGL_NOERROR override hides from the
 * application. One report per (call site, error code) pair. */
void ffp_trace_err(const char* where) {
    GLenum err;
    if (!trace_ffp) return;
    err = es3_functions.glGetError();
    if (err == GL_NO_ERROR) return;
    if (err == ffp_err_last && strcmp(where, ffp_err_where) == 0) return;
    ffp_err_last = err;
    ffp_err_where = where;
    FFP_TRACE("LTW-FFP: GL ERROR 0x%04x at [%s] (draw #%lu)\n", err, where, ffp_draw_count);
}

/* Clears errors queued by earlier work so that the next check only reports
 * what the draw itself produced. */
void ffp_trace_drain(void) {
    if (!trace_ffp) return;
    for (int i = 0; i < 64; i++) {
        if (es3_functions.glGetError() == GL_NO_ERROR) return;
    }
}

/* Confirms the FFP program really is current before the draw is issued. */
void ffp_trace_current_program(GLuint want) {
    GLint cur = 0;
    if (!trace_ffp) return;
    es3_functions.glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
    if ((GLuint)cur != want) {
        FFP_TRACE("LTW-FFP: *** GL_CURRENT_PROGRAM is %d but expected %u (draw #%lu)\n",
                  cur, want, ffp_draw_count);
    }
}

void ffp_trace_glerror(GLenum mode, GLsizei count) {
    ffp_trace_err("after-draw");
}

void ffp_trace_note(const char* fmt, int a, int b) {
    if (!trace_ffp) return;
    FFP_TRACE("LTW-FFP: %s (a=0x%x b=%d)\n", fmt, a, b);
}

/* ------------------------------------------------------------------------- */
/* Pixel probe                                                                */
/*                                                                           */
/* The state the trace prints has all looked correct while the frame stayed  */
/* empty, so measure the output instead of inferring it. The framebuffer is   */
/* sampled either side of one draw and the two differenced, which isolates    */
/* exactly what that draw contributed regardless of what preceded it.        */
/*                                                                           */
/* glReadPixels stalls the pipeline, so this is opt-in and budgeted per draw  */
/* path rather than per draw call -- otherwise the whole budget is spent on   */
/* the first few frames. LTW_PROBE_PIXELS=<n> enables it with n draws per    */
/* path; LTW_PROBE_ONLY=<path> restricts it to a single path.                 */
/* ------------------------------------------------------------------------- */
#define FFP_PROBE_COLS 32
#define FFP_PROBE_ROWS 16
#define FFP_PROBE_PATHS 8

static bool probe_on = false;
static int probe_budget = 6;
static const char* probe_only = NULL;

/* remaining budget per draw path, so the immediate and array paths each get
 * sampled instead of the session's first N draws */
static const char* probe_paths[FFP_PROBE_PATHS];
static int probe_left[FFP_PROBE_PATHS];
static int probe_npaths = 0;

static unsigned char* probe_before = NULL;
static unsigned char* probe_after = NULL;
static long probe_cap = 0;
static GLint probe_vp[4] = {0, 0, 0, 0};
static GLint probe_fbo = -1;
static const char* probe_armed = NULL;

static int probe_path_index(const char* entry) {
    int i;
    for (i = 0; i < probe_npaths; i++)
        if (!strcmp(probe_paths[i], entry)) return i;
    if (probe_npaths >= FFP_PROBE_PATHS) return -1;
    probe_paths[probe_npaths] = entry;
    probe_left[probe_npaths] = probe_budget;
    return probe_npaths++;
}

/* env_istrue only accepts "=1", so the budget is read straight from the
 * environment instead: LTW_PROBE_PIXELS=<n>, defaulting to 6. */
static bool probe_requested(void) {
    static int cached = -1;
    if (cached < 0) cached = getenv("LTW_PROBE_PIXELS") != NULL;
    return cached != 0;
}

static void ffp_probe_init(void) {
    const char* n;
    if (probe_on) return;
    if (!probe_requested()) return;
    probe_on = true;
    n = getenv("LTW_PROBE_PIXELS");
    if (n && atoi(n) > 0) probe_budget = atoi(n);
    probe_only = getenv("LTW_PROBE_ONLY");
    FFP_TRACE("LTW-PROBE: enabled, %d draw(s) per path%s%s\n", probe_budget,
              probe_only ? ", only " : "", probe_only ? probe_only : "");
    FFP_TRACE("LTW-PROBE: NOTE reads stall the GPU and drain the error queue\n");
}

/* Spends one unit of this path's budget and marks it as armed, so the matching
 * ffp_probe_report() knows the sample belongs to this draw. */
void ffp_probe_arm(const char* entry) {
    int idx;
    probe_armed = NULL;
    if (!probe_requested()) return;
    ffp_probe_init();
    if (probe_only && strcmp(probe_only, entry)) return;
    idx = probe_path_index(entry);
    if (idx < 0 || probe_left[idx] <= 0) return;
    probe_left[idx]--;
    probe_armed = entry;
}

static bool probe_read(unsigned char** dst, GLint vp[4], GLint* fbo) {
    GLenum err;
    long need;
    es3_functions.glGetIntegerv(GL_VIEWPORT, vp);
    es3_functions.glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, fbo);
    if (vp[2] <= 0 || vp[3] <= 0) return false;
    need = (long)vp[2] * vp[3] * 4;
    if (need > probe_cap) {
        unsigned char* n = realloc(probe_before, need);
        if (!n) return false;
        probe_before = n;
        n = realloc(probe_after, need);
        if (!n) return false;
        probe_after = n;
        probe_cap = need;
    }
    if (!*dst) return false;
    {
        int guard = 0;
        while (es3_functions.glGetError() != GL_NO_ERROR && ++guard < 64) { }
    }
    es3_functions.glReadPixels(vp[0], vp[1], vp[2], vp[3], GL_RGBA, GL_UNSIGNED_BYTE, *dst);
    err = es3_functions.glGetError();
    if (err != GL_NO_ERROR) {
        FFP_TRACE("LTW-PROBE: readPixels failed 0x%x vp=%dx%d\n", err, vp[2], vp[3]);
        return false;
    }
    return true;
}

void ffp_probe_sample(void) {
    if (!probe_armed) return;
    if (!probe_read(&probe_before, probe_vp, &probe_fbo)) probe_armed = NULL;
}

void ffp_probe_report(void) {
    const char* entry = probe_armed;
    GLint vp[4] = {0, 0, 0, 0};
    GLint fbo = -1;
    long total, changed = 0, p;
    int x, y;
    probe_armed = NULL;
    if (!entry) return;
    if (!probe_read(&probe_after, vp, &fbo)) return;
    if (fbo != probe_fbo || vp[2] != probe_vp[2] || vp[3] != probe_vp[3]) {
        FFP_TRACE("LTW-PROBE: framebuffer/viewport moved mid-draw, sample dropped\n");
        return;
    }
    total = (long)vp[2] * vp[3];
    for (p = 0; p < total; p++)
        if (memcmp(&probe_before[p * 4], &probe_after[p * 4], 4)) changed++;

    FFP_TRACE("LTW-PROBE: draw#%lu via=%s mode=0x%04x count=%d fbo=%d vp=%dx%d@%d,%d\n",
              ffp_draw_count, entry, ffp_entry_mode, ffp_entry_count, fbo,
              vp[2], vp[3], probe_vp[0], probe_vp[1]);
    FFP_TRACE("LTW-PROBE:   %ld/%ld px changed by this draw (%.2f%%)\n",
              changed, total, 100.0 * (double)changed / (double)(total ? total : 1));
    FFP_TRACE("LTW-PROBE:   where (cell = %dx%d px, '.' = untouched):\n",
              vp[2] / FFP_PROBE_COLS, vp[3] / FFP_PROBE_ROWS);
    for (y = FFP_PROBE_ROWS - 1; y >= 0; y--) {
        FFP_TRACE("LTW-PROBE:     ");
        for (x = 0; x < FFP_PROBE_COLS; x++) {
            int x0 = x * vp[2] / FFP_PROBE_COLS, x1 = (x + 1) * vp[2] / FFP_PROBE_COLS;
            int y0 = y * vp[3] / FFP_PROBE_ROWS, y1 = (y + 1) * vp[3] / FFP_PROBE_ROWS;
            int cx, cy, n = 0, tot = 0, frac;
            for (cy = y0; cy < y1; cy++) {
                for (cx = x0; cx < x1; cx++, tot++) {
                    long q = ((long)cy * vp[2] + cx) * 4;
                    if (memcmp(&probe_before[q], &probe_after[q], 4)) n++;
                }
            }
            frac = tot ? (n * 9) / tot : 0;
            FFP_TRACE("%c", frac <= 0 ? '.' : "123456789"[frac - 1]);
        }
        FFP_TRACE("\n");
    }
}

void ffp_trace_ptr(const char* label, const void* ap);

void ffp_trace_ptr(const char* label, const void* ap) {
    const ffp_pointer_t* a = (const ffp_pointer_t*)ap;
    FFP_TRACE("LTW-FFP:   %-9s enabled=%d set=%d buffer=%u size=%d type=0x%04x stride=%d offset=%d\n",
              label, a->enabled, a->set, a->buffer, a->size, a->type, a->stride, (int)(long)a->ptr);
}
