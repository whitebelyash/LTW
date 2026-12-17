#include "ffp_internal.h"

/* ------------------------------------------------------------------------- */
/* Attribute / vertex helpers                                                */
/* ------------------------------------------------------------------------- */

static GLenum ffp_array_loc(int kind) {
    if (kind < 5) return (GLenum)kind;
    return FFP_LOC_TEXCOORD0 + (kind - 5);
}

static GLint ffp_array_defsize(int kind) {
    if (kind == 1) return 3;
    if (kind == 4) return 1;
    return 4;
}

static GLboolean ffp_array_norm(int kind, GLenum type) {
    if (kind != 1 && kind != 2 && kind != 3) return GL_FALSE;
    switch (type) {
        case GL_BYTE:
        case GL_UNSIGNED_BYTE:
        case GL_SHORT:
        case GL_UNSIGNED_SHORT:
        case GL_INT:
        case GL_UNSIGNED_INT:
            return GL_TRUE;
        default:
            return GL_FALSE;
    }
}

/* Apply the current fixed-function client arrays to the ES attribute state.
 * Only attributes whose descriptor actually changed are re-specified, and
 * array buffer binds are batched so shared-buffer interleaved layouts do not
 * rebind the same VBO for every attribute. */
void ffp_apply_arrays(ffp_context_t* c) {
    ffp_state_t* s = &c->state;
    ffp_attr_cache_t* ac = &c->attr_cache;
    GLuint app_bound = current_context ? current_context->bound_buffers[0] : 0;
    GLuint bound = app_bound;
    bool was_valid = ac->valid;
    int kind;
    FFP_MARK(c);
    for (kind = 0; kind < FFP_ARRAY_COUNT; kind++) {
        ffp_pointer_t* a = ffp_state_array_slot(s, kind);
        GLenum loc = ffp_array_loc(kind);
        bool want = a->enabled && a->set;
        if (!was_valid || ac->enabled[kind] != want) {
            if (want) es3_functions.glEnableVertexAttribArray(loc);
            else es3_functions.glDisableVertexAttribArray(loc);
            ac->enabled[kind] = want;
        }
        if (want) {
            GLint eff = a->size ? a->size : ffp_array_defsize(kind);
            bool same = was_valid && ac->ptr_valid[kind] &&
                        ac->ptr[kind].size == eff &&
                        ac->ptr[kind].type == a->type &&
                        ac->ptr[kind].stride == a->stride &&
                        ac->ptr[kind].ptr == a->ptr &&
                        ac->ptr[kind].buffer == a->buffer;
            if (!same) {
                if (bound != a->buffer) {
                    es3_functions.glBindBuffer(GL_ARRAY_BUFFER, a->buffer);
                    bound = a->buffer;
                }
                es3_functions.glVertexAttribPointer(loc, eff, a->type,
                                                    ffp_array_norm(kind, a->type),
                                                    a->stride, a->ptr);
                ac->ptr[kind].size = eff;
                ac->ptr[kind].type = a->type;
                ac->ptr[kind].stride = a->stride;
                ac->ptr[kind].ptr = a->ptr;
                ac->ptr[kind].buffer = a->buffer;
                ac->ptr_valid[kind] = true;
            }
        } else {
            float vals[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            int n = 4;
            if (kind == 0) {
                vals[3] = 1.0f;
            } else if (kind == 1) {
                vals[0] = s->current_normal[0];
                vals[1] = s->current_normal[1];
                vals[2] = s->current_normal[2];
                n = 3;
            } else if (kind == 2) {
                memcpy(vals, s->current_color, sizeof(float) * 4);
            } else if (kind == 3) {
                memcpy(vals, s->current_secondary, sizeof(float) * 4);
            } else if (kind == 4) {
                vals[0] = s->current_fogcoord;
                n = 1;
            } else {
                memcpy(vals, s->current_texcoord[kind - 5], sizeof(float) * 4);
            }
            if (!was_valid || !ac->const_valid[kind] ||
                memcmp(ac->const_val[kind], vals, sizeof(float) * n) != 0) {
                if (n == 1) es3_functions.glVertexAttrib1f(loc, vals[0]);
                else if (n == 3) es3_functions.glVertexAttrib3f(loc, vals[0], vals[1], vals[2]);
                else es3_functions.glVertexAttrib4f(loc, vals[0], vals[1], vals[2], vals[3]);
                memcpy(ac->const_val[kind], vals, sizeof(vals));
                ac->const_valid[kind] = true;
            }
        }
    }
    ac->valid = true;
    if (bound != app_bound) es3_functions.glBindBuffer(GL_ARRAY_BUFFER, app_bound);
}

/* ------------------------------------------------------------------------- */
/* Draw path                                                                 */
/* ------------------------------------------------------------------------- */

static GLuint ffp_read_index(GLenum type, const void* base, GLsizei i) {
    switch (type) {
        case GL_UNSIGNED_BYTE: return ((const GLubyte*)base)[i];
        case GL_UNSIGNED_SHORT: return ((const GLushort*)base)[i];
        case GL_UNSIGNED_INT: return ((const GLuint*)base)[i];
        default: return 0;
    }
}

static bool ffp_mode_native(GLenum mode) {
    switch (mode) {
        case GL_POINTS:
        case GL_LINES:
        case GL_LINE_LOOP:
        case GL_LINE_STRIP:
        case GL_TRIANGLES:
        case GL_TRIANGLE_STRIP:
        case GL_TRIANGLE_FAN:
            return true;
        default:
            return false;
    }
}

static void ffp_ensure_idx(ffp_context_t* c, int n) {
    if (n <= c->idx_capacity) return;
    int newcap = c->idx_capacity ? c->idx_capacity * 2 : 256;
    while (newcap < n) newcap *= 2;
    GLuint* ni = realloc(c->idx_scratch, sizeof(GLuint) * newcap);
    if (!ni) return;
    c->idx_scratch = ni;
    c->idx_capacity = newcap;
}

/* Issue a draw, converting quads/polygons to triangles when required. */
int ffp_type_size(GLenum type) {
    switch (type) {
        case GL_BYTE:
        case GL_UNSIGNED_BYTE: return 1;
        case GL_SHORT:
        case GL_UNSIGNED_SHORT:
        case GL_HALF_FLOAT: return 2;
        case GL_INT:
        case GL_UNSIGNED_INT:
        case GL_FLOAT: return 4;
        case GL_DOUBLE: return 8;
        default: return 0;
    }
}

static int ffp_universal_slot(GLenum mode) {
    if (mode == GL_QUADS) return 0;
    if (mode == GL_QUAD_STRIP) return 1;
    if (mode == GL_POLYGON) return 2;
    return -1;
}

static int ffp_universal_index_count(GLenum mode, GLsizei count) {
    if (mode == GL_QUADS) return (int)(count / 4) * 6;
    if (mode == GL_QUAD_STRIP) return count >= 4 ? ((int)(count - 2) / 2) * 6 : 0;
    if (mode == GL_POLYGON) return count >= 3 ? (int)(count - 2) * 3 : 0;
    return 0;
}

/* The converted index streams for GL_QUADS / GL_QUAD_STRIP / GL_POLYGON are
 * prefix-stable, so a single buffer can be built once and reused for any
 * draw of that mode. */
static void ffp_fill_universal_indices(GLenum mode, GLuint* out, int n) {
    int k;
    if (mode == GL_QUADS) {
        for (k = 0; k * 6 + 5 < n; k++) {
            GLuint b = (GLuint)(k * 4);
            out[k * 6 + 0] = b; out[k * 6 + 1] = b + 1; out[k * 6 + 2] = b + 2;
            out[k * 6 + 3] = b; out[k * 6 + 4] = b + 2; out[k * 6 + 5] = b + 3;
        }
    } else if (mode == GL_QUAD_STRIP) {
        for (k = 0; k * 6 + 5 < n; k++) {
            GLuint b = (GLuint)(k * 2);
            out[k * 6 + 0] = b; out[k * 6 + 1] = b + 1; out[k * 6 + 2] = b + 3;
            out[k * 6 + 3] = b; out[k * 6 + 4] = b + 3; out[k * 6 + 5] = b + 2;
        }
    } else {
        for (k = 0; k * 3 + 2 < n; k++) {
            out[k * 3 + 0] = 0;
            out[k * 3 + 1] = (GLuint)(k + 1);
            out[k * 3 + 2] = (GLuint)(k + 2);
        }
    }
}

static void ffp_issue(GLenum mode, GLsizei count, bool indexed, GLenum itype, const void* iptr, GLint first, GLint basevertex) {
    ffp_context_t* c = FFP;
    bool mapped = false;
    bool native = ffp_mode_native(mode);
    if (!c) return;
    if (native && basevertex == 0) {
        ffp_probe_arm(ffp_entry);
        ffp_probe_sample();
        if (indexed) es3_functions.glDrawElements(mode, count, itype, iptr);
        else es3_functions.glDrawArrays(mode, first, count);
        ffp_trace_current_program(c->program);
        ffp_trace_err("draw-native");
        ffp_probe_report();
        return;
    }
    if (count <= 0) return;
    if (!native && count < 3) { ffp_trace_note("mode=0x%04x count=%d DROPPED count<3", mode, count); return; }
    if (!indexed && basevertex == 0 && first == 0 && ffp_universal_slot(mode) >= 0) {
        int slot = ffp_universal_slot(mode);
        int n = ffp_universal_index_count(mode, count);
        GLuint prevIbo = current_context ? current_context->bound_element_buffer : 0;
        GLuint bound = prevIbo;
        if (n == 0) return;
        if (c->quad_ibos[slot] == 0) es3_functions.glGenBuffers(1, &c->quad_ibos[slot]);
        if (c->quad_ibo_caps[slot] < n) {
            int cap = c->quad_ibo_caps[slot] ? c->quad_ibo_caps[slot] : 768;
            while (cap < n) cap *= 2;
            cap -= cap % 6;
            if (cap < n) cap += 6;
            ffp_ensure_idx(c, cap);
            if (!c->idx_scratch) return;
            ffp_fill_universal_indices(mode, c->idx_scratch, cap);
            es3_functions.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, c->quad_ibos[slot]);
            bound = c->quad_ibos[slot];
            if (current_context) current_context->bound_element_buffer = bound;
            es3_functions.glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(GLuint) * cap, c->idx_scratch, GL_STATIC_DRAW);
            c->quad_ibo_caps[slot] = cap;
        }
        if (bound != c->quad_ibos[slot]) {
            es3_functions.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, c->quad_ibos[slot]);
            bound = c->quad_ibos[slot];
            if (current_context) current_context->bound_element_buffer = bound;
        }
        ffp_probe_arm(ffp_entry);
        ffp_probe_sample();
        es3_functions.glDrawElements(GL_TRIANGLES, n, GL_UNSIGNED_INT, 0);
        ffp_trace_current_program(c->program);
        ffp_trace_err("draw-elements");
        ffp_probe_report();
        if (bound != prevIbo) {
            es3_functions.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, prevIbo);
            if (current_context) current_context->bound_element_buffer = prevIbo;
        }
        ffp_trace_glerror(mode, count);
        return;
    }
    ffp_ensure_idx(c, native ? count : count * 3 + 6);
    if (!c->idx_scratch) return;
    /* If indices live in a buffer object, map them so we can read them on host. */
    if (indexed) {
        GLuint elemBuf = current_context ? current_context->bound_element_buffer : 0;
        if (elemBuf != 0) {
            int ts = ffp_type_size(itype);
            void* map = NULL;
            if (ts > 0)
                map = es3_functions.glMapBufferRange(GL_ELEMENT_ARRAY_BUFFER, (GLintptr)iptr,
                                                     (GLsizeiptr)count * ts, GL_MAP_READ_BIT);
            if (map == NULL) return; /* cannot convert safely */
            iptr = map;
            mapped = true;
        }
    }
    {
        GLuint* out = c->idx_scratch;
        int n = 0;
        int i;
        GLuint prevIbo = current_context ? current_context->bound_element_buffer : 0;
        GLenum draw_mode = GL_TRIANGLES;
#define SRC(k) (indexed ? (GLuint)((GLint)ffp_read_index(itype, iptr, (k)) + basevertex) : (GLuint)(first + (k)))
        if (native) {
            for (i = 0; i < count; i++) out[n++] = SRC(i);
            draw_mode = mode;
        } else if (mode == GL_QUADS) {
            for (i = 0; i + 3 < count; i += 4) {
                GLuint a = SRC(i), b = SRC(i + 1), cix = SRC(i + 2), d = SRC(i + 3);
                out[n++] = a; out[n++] = b; out[n++] = cix;
                out[n++] = a; out[n++] = cix; out[n++] = d;
            }
        } else if (mode == GL_QUAD_STRIP) {
            for (i = 0; i + 3 < count; i += 2) {
                GLuint a = SRC(i), b = SRC(i + 1), cix = SRC(i + 3), d = SRC(i + 2);
                out[n++] = a; out[n++] = b; out[n++] = cix;
                out[n++] = a; out[n++] = cix; out[n++] = d;
            }
        } else { /* GL_POLYGON: triangle fan */
            for (i = 1; i + 1 < count; i++) {
                out[n++] = SRC(0); out[n++] = SRC(i); out[n++] = SRC(i + 1);
            }
        }
#undef SRC
        if (mapped) {
            es3_functions.glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
            mapped = false;
        }
        if (n == 0) { ffp_trace_note("mode=0x%04x DROPPED n==0", mode, 0); return; }
        if (c->stream_ibo == 0) es3_functions.glGenBuffers(1, &c->stream_ibo);
        es3_functions.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, c->stream_ibo);
        if (current_context) current_context->bound_element_buffer = c->stream_ibo;
        ffp_trace_err("bind_ibo");
        es3_functions.glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(GLuint) * n, out, GL_STREAM_DRAW);
        ffp_trace_err("ibo_bufferdata");
        ffp_probe_arm(ffp_entry);
        ffp_probe_sample();
        es3_functions.glDrawElements(draw_mode, n, GL_UNSIGNED_INT, 0);
        ffp_trace_current_program(c->program);
        ffp_trace_err("draw-elements");
        ffp_probe_report();
        if (prevIbo != c->stream_ibo) {
            es3_functions.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, prevIbo);
            if (current_context) current_context->bound_element_buffer = prevIbo;
        }
        ffp_trace_glerror(mode, count);
    }
}

static void ffp_begin_draw(ffp_context_t* c, bool apply_arrays) {
    ffp_ensure_program(c);
    if (c->program == 0) {
        if (ffp_trace_on() && trace_draws_left > 0) {
            trace_draws_left--;
            FFP_TRACE("LTW-FFP: draw SKIPPED, no program (failed=%d)\n", c->program_failed);
        }
        return;
    }
    if (!current_context || current_context->gl_program != c->program) {
        es3_functions.glUseProgram(c->program);
        if (current_context) current_context->gl_program = c->program;
    }
    if (c->uniform_program != c->program) {
        c->uniform_program = c->program;
        c->uniform_dirty |= FFP_U_ALL;
    }
    if (c->uniform_dirty) {
        uint32_t mask = c->uniform_dirty;
        c->uniform_dirty = 0;
        ffp_upload_uniforms(c, mask);
    }
    if (apply_arrays) ffp_apply_arrays(c);
    ffp_trace_drain();
    ffp_trace_err("pre-draw");
    /* The world renders with lighting off, so lit draws are exactly the
     * entity / hand / inventory set. */
    if (ffp_trace_on() && c->state.lighting && trace_lit_left > 0) {
        ffp_state_t* t = &c->state;
        trace_lit_left--;
        FFP_TRACE("LTW-FFP: LIT draw#%lu via=%s mode=0x%04x count=%d two_side=%d localViewer=%d "
                  "colorSum=%d colMat=%d mode=0x%x\n",
                  ffp_draw_count, ffp_entry, ffp_entry_mode, ffp_entry_count,
                  t->light.two_side, t->light.local_viewer, t->color_sum,
                  t->color_material, t->color_material_mode);
        FFP_TRACE("LTW-FFP:     lights[0..7]=%d%d%d%d%d%d%d%d  light0 pos=(%g %g %g w%g) "
                  "diff=(%g %g %g) atten=(%g %g %g)\n",
                  t->light.enabled[0], t->light.enabled[1], t->light.enabled[2], t->light.enabled[3],
                  t->light.enabled[4], t->light.enabled[5], t->light.enabled[6], t->light.enabled[7],
                  t->light.position[0][0], t->light.position[0][1], t->light.position[0][2],
                  t->light.position[0][3], t->light.diffuse[0][0], t->light.diffuse[0][1],
                  t->light.diffuse[0][2], t->light.atten[0][0], t->light.atten[0][1], t->light.atten[0][2]);
        FFP_TRACE("LTW-FFP:     matAmb=(%g %g %g) matDif=(%g %g %g) matEmis=(%g %g %g) "
                  "globalAmb=(%g %g %g) curColor=(%g %g %g %g)\n",
                  t->material_front.ambient[0], t->material_front.ambient[1], t->material_front.ambient[2],
                  t->material_front.diffuse[0], t->material_front.diffuse[1], t->material_front.diffuse[2],
                  t->material_front.emission[0], t->material_front.emission[1], t->material_front.emission[2],
                  t->light.model_ambient[0], t->light.model_ambient[1], t->light.model_ambient[2],
                  t->current_color[0], t->current_color[1], t->current_color[2], t->current_color[3]);
        ffp_trace_ptr("vertex", &t->vertex_array);
        ffp_trace_ptr("normal", &t->normal_array);
        ffp_trace_ptr("color", &t->color_array);
        ffp_trace_ptr("texcoord0", &t->texcoord_array[0]);
    }
    /* The empty-hand quad carries position and texcoord only. With no colour
     * array the shader falls back to the current colour, so a stale or
     * transparent glColor would make it vanish. */
    if (ffp_trace_on() && !c->state.color_array.enabled && trace_nocolor_left > 0) {
        ffp_state_t* t = &c->state;
        trace_nocolor_left--;
        FFP_TRACE("LTW-FFP: NOCOLOR draw#%lu via=%s mode=0x%04x count=%d lit=%d tex=%d alphaTest=%d "
                  "env0=0x%x curColor=(%g %g %g %g)\n",
                  ffp_draw_count, ffp_entry, ffp_entry_mode, ffp_entry_count,
                  t->lighting, t->tex.enabled[0], t->alpha_test,
                  t->tex.env_mode[0], t->current_color[0], t->current_color[1],
                  t->current_color[2], t->current_color[3]);
        ffp_trace_ptr("vertex", &t->vertex_array);
        ffp_trace_ptr("texcoord0", &t->texcoord_array[0]);
        {
            GLint tex0 = 0, fb = 0, vp[4] = {0,0,0,0};
            es3_functions.glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
            es3_functions.glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fb);
            es3_functions.glGetIntegerv(GL_VIEWPORT, vp);
            FFP_TRACE("LTW-FFP:     alphaFunc=0x%x alphaRef=%g texBound=%d fbo=%d viewport=%dx%d@%d,%d\n",
                      t->alpha_func, t->alpha_ref, tex0, fb, vp[2], vp[3], vp[0], vp[1]);
            FFP_TRACE("LTW-FFP:     modelview=[%g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g]\n",
                      t->modelview[0],t->modelview[1],t->modelview[2],t->modelview[3],
                      t->modelview[4],t->modelview[5],t->modelview[6],t->modelview[7],
                      t->modelview[8],t->modelview[9],t->modelview[10],t->modelview[11],
                      t->modelview[12],t->modelview[13],t->modelview[14],t->modelview[15]);
            FFP_TRACE("LTW-FFP:     projection=[%g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g]\n",
                      t->projection[0],t->projection[1],t->projection[2],t->projection[3],
                      t->projection[4],t->projection[5],t->projection[6],t->projection[7],
                      t->projection[8],t->projection[9],t->projection[10],t->projection[11],
                      t->projection[12],t->projection[13],t->projection[14],t->projection[15]);
        }
    }
    if (ffp_trace_on() && trace_draws_left > 0) {
        trace_draws_left--;
        ffp_state_t* s = &c->state;
        FFP_TRACE("LTW-FFP: draw program=%u lighting=%d normalize=%d texEnabled=%d envMode0=0x%04x\n",
               c->program, s->lighting, s->normalize, s->tex.enabled[0], s->tex.env_mode[0]);
        FFP_TRACE("LTW-FFP:   fog on=%d mode=0x%04x start=%g end=%g density=%g color=[%g %g %g %g]\n",
               s->fog_enabled, s->fog_mode, s->fog_start, s->fog_end, s->fog_density,
               s->fog_color[0], s->fog_color[1], s->fog_color[2], s->fog_color[3]);
        FFP_TRACE("LTW-FFP:   alphaTest=%d func=0x%04x ref=%g colorSum=%d\n",
               s->alpha_test, s->alpha_func, s->alpha_ref, s->color_sum);
        FFP_TRACE("LTW-FFP:   texmatrix0=[%g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g]\n",
               s->texture[0][0], s->texture[0][4], s->texture[0][8], s->texture[0][12],
               s->texture[0][1], s->texture[0][5], s->texture[0][9], s->texture[0][13],
               s->texture[0][2], s->texture[0][6], s->texture[0][10], s->texture[0][14],
               s->texture[0][3], s->texture[0][7], s->texture[0][11], s->texture[0][15]);
        FFP_TRACE("LTW-FFP:   modelview=[%g %g %g %g | %g %g %g %g]\n",
               s->modelview[0], s->modelview[4], s->modelview[8], s->modelview[12],
               s->modelview[1], s->modelview[5], s->modelview[9], s->modelview[13]);
        FFP_TRACE("LTW-FFP:   projection=[%g %g %g %g | %g %g %g %g]\n",
               s->projection[0], s->projection[4], s->projection[8], s->projection[12],
               s->projection[1], s->projection[5], s->projection[9], s->projection[13]);
        ffp_trace_ptr("vertex", &s->vertex_array);
        ffp_trace_ptr("color", &s->color_array);
        ffp_trace_ptr("texcoord0", &s->texcoord_array[0]);
        ffp_trace_ptr("normal", &s->normal_array);
    }
}

static void ffp_end_draw(void) {
    if (!current_context) return;
    if (current_context->program != 0) {
        es3_functions.glUseProgram(current_context->program);
        current_context->gl_program = current_context->program;
    }
}

/* ------------------------------------------------------------------------- */
/* Immediate mode                                                            */
/* ------------------------------------------------------------------------- */

static void ffp_imm_reserve(ffp_context_t* c, int extra) {
    if (c->imm_count + extra <= c->imm_capacity) return;
    int newcap = c->imm_capacity ? c->imm_capacity * 2 : 256;
    while (newcap < c->imm_count + extra) newcap *= 2;
    ffp_vert_t* nv = realloc(c->imm_verts, sizeof(ffp_vert_t) * newcap);
    if (!nv) return;
    c->imm_verts = nv;
    c->imm_capacity = newcap;
}

void ffp_imm_push(ffp_context_t* c, const float* pos) {
    ffp_state_t* s = &c->state;
    ffp_vert_t* v;
    ffp_imm_reserve(c, 1);
    if (!c->imm_verts) return;
    v = &c->imm_verts[c->imm_count++];
    v->position[0] = pos[0]; v->position[1] = pos[1]; v->position[2] = pos[2]; v->position[3] = pos[3];
    v->normal[0] = s->current_normal[0]; v->normal[1] = s->current_normal[1]; v->normal[2] = s->current_normal[2];
    memcpy(v->color, s->current_color, sizeof(float) * 4);
    memcpy(v->secondary, s->current_secondary, sizeof(float) * 4);
    v->fogcoord = s->current_fogcoord;
    memcpy(v->texcoord, s->current_texcoord, sizeof(float) * 4 * FFP_MAX_TEX);
}

/* Point the fixed attributes at the immediate vertex buffer. */
static const void* ffp_imm_offset(int kind) {
    switch (kind) {
        case 0: return (const void*)offsetof(ffp_vert_t, position);
        case 1: return (const void*)offsetof(ffp_vert_t, normal);
        case 2: return (const void*)offsetof(ffp_vert_t, color);
        case 3: return (const void*)offsetof(ffp_vert_t, secondary);
        case 4: return (const void*)offsetof(ffp_vert_t, fogcoord);
        default: return (const void*)(offsetof(ffp_vert_t, texcoord) + sizeof(float) * 4 * (kind - 5));
    }
}

/* Point the fixed attributes at the immediate vertex buffer. */
static void ffp_imm_bind(ffp_context_t* c) {
    size_t stride = sizeof(ffp_vert_t);
    ffp_attr_cache_t* ac = &c->attr_cache;
    GLuint app_bound = current_context ? current_context->bound_buffers[0] : 0;
    bool need_setup = !ac->valid;
    int kind;
    if (!need_setup) {
        for (kind = 0; kind < FFP_ARRAY_COUNT; kind++) {
            ffp_pointer_t* p = &ac->ptr[kind];
            if (!ac->enabled[kind] || !ac->ptr_valid[kind] ||
                p->size != ffp_array_defsize(kind) || p->type != GL_FLOAT ||
                p->stride != (GLsizei)stride || p->ptr != ffp_imm_offset(kind) ||
                p->buffer != c->imm_vbo) {
                need_setup = true;
                break;
            }
        }
    }
    if (c->imm_vbo == 0) es3_functions.glGenBuffers(1, &c->imm_vbo);
    if (app_bound != c->imm_vbo) es3_functions.glBindBuffer(GL_ARRAY_BUFFER, c->imm_vbo);
    es3_functions.glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(stride * c->imm_count), c->imm_verts, GL_STREAM_DRAW);
    if (need_setup) {
        for (kind = 0; kind < FFP_ARRAY_COUNT; kind++) {
            GLenum loc = ffp_array_loc(kind);
            const void* off = ffp_imm_offset(kind);
            es3_functions.glVertexAttribPointer(loc, ffp_array_defsize(kind), GL_FLOAT, GL_FALSE, stride, off);
            es3_functions.glEnableVertexAttribArray(loc);
            ac->enabled[kind] = true;
            ac->ptr[kind].size = ffp_array_defsize(kind);
            ac->ptr[kind].type = GL_FLOAT;
            ac->ptr[kind].stride = (GLsizei)stride;
            ac->ptr[kind].ptr = off;
            ac->ptr[kind].buffer = c->imm_vbo;
            ac->ptr[kind].set = true;
            ac->ptr_valid[kind] = true;
        }
        ac->valid = true;
    }
    /* Restore the application's array buffer binding (tracked internally). */
    if (app_bound != c->imm_vbo) es3_functions.glBindBuffer(GL_ARRAY_BUFFER, app_bound);
}

void ffp_imm_flush(ffp_context_t* c) {
    if (c->imm_count == 0) return;
    ffp_draw_count++;
    ffp_entry = "immediate";
    ffp_entry_mode = c->state.begin_mode;
    ffp_entry_count = c->imm_count;
    ffp_begin_draw(c, false);
    if (c->program != 0) {
        ffp_imm_bind(c);
        ffp_issue(c->state.begin_mode, c->imm_count, false, 0, NULL, 0, 0);
    }
    c->imm_count = 0;
    ffp_end_draw();
}

/* ------------------------------------------------------------------------- */
/* Draw API                                                                  */
/* ------------------------------------------------------------------------- */

static bool ffp_snapshot_array(const ffp_pointer_t* a, GLint first, GLsizei count,
                               ffp_pointer_t* out, void** data_out, size_t* size_out) {
    int comps, elem_size;
    size_t stride, total, offset;
    void* copy;
    *out = *a;
    *data_out = NULL;
    if (size_out) *size_out = 0;
    if (!a->enabled || !a->set || count <= 0) return true;
    if (first < 0) return false;
    comps = a->size > 0 ? a->size : 1;
    elem_size = ffp_type_size(a->type) * comps;
    if (elem_size <= 0) return false;
    stride = a->stride ? (size_t)a->stride : (size_t)elem_size;
    if (stride < (size_t)elem_size) return false;
    total = (size_t)(count - 1) * stride + (size_t)elem_size;
    copy = malloc(total ? total : 1);
    if (!copy) return false;
    if (a->buffer == 0) {
        const unsigned char* src = (const unsigned char*)a->ptr;
        if (!src) { free(copy); return false; }
        memcpy(copy, src + (size_t)first * stride, total);
    } else {
        GLint prev = current_context ? (GLint)current_context->bound_buffers[0] : 0;
        GLint size = 0;
        const unsigned char* map = NULL;
        offset = (size_t)(uintptr_t)a->ptr + (size_t)first * stride;
        es3_functions.glBindBuffer(GL_ARRAY_BUFFER, a->buffer);
        es3_functions.glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &size);
        if (size > 0) map = es3_functions.glMapBufferRange(GL_ARRAY_BUFFER, 0, size, GL_MAP_READ_BIT);
        if (map && offset + total <= (size_t)size) memcpy(copy, map + offset, total);
        else { free(copy); copy = NULL; }
        if (map) es3_functions.glUnmapBuffer(GL_ARRAY_BUFFER);
        if ((GLuint)prev != a->buffer) es3_functions.glBindBuffer(GL_ARRAY_BUFFER, (GLuint)prev);
        if (!copy) return false;
    }
    out->ptr = copy;
    out->buffer = 0;
    *data_out = copy;
    if (size_out) *size_out = total;
    return true;
}

ffp_arraysnap_t* ffp_capture_arrays(ffp_context_t* c, GLint first, GLsizei count) {
    ffp_arraysnap_t* snap = calloc(1, sizeof(*snap));
    size_t sizes[FFP_ARRAY_COUNT];
    size_t offs[FFP_ARRAY_COUNT];
    size_t total = 0;
    int i;
    if (!snap) return NULL;
    memset(sizes, 0, sizeof(sizes));
    memset(offs, 0, sizeof(offs));
    for (i = 0; i < FFP_ARRAY_COUNT; i++) {
        if (!ffp_snapshot_array(&c->rec_arrays[i], first, count, &snap->ptr[i], &snap->data[i], &sizes[i])) {
            snap->ptr[i] = c->rec_arrays[i];
            snap->ptr[i].enabled = false;
            snap->ptr[i].set = false;
            snap->data[i] = NULL;
            sizes[i] = 0;
        }
        if (snap->data[i] && sizes[i] > 0) {
            offs[i] = (total + 15u) & ~(size_t)15u;
            total = offs[i] + sizes[i];
        }
    }
    /* Upload the captured arrays into one persistent VBO so replaying the
     * display list does not push client memory on every draw. */
    if (total > 0) {
        GLuint vbo = 0;
        GLuint prev = current_context ? current_context->bound_buffers[0] : 0;
        es3_functions.glGenBuffers(1, &vbo);
        if (vbo != 0) {
            es3_functions.glBindBuffer(GL_ARRAY_BUFFER, vbo);
            es3_functions.glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)total, NULL, GL_STATIC_DRAW);
            for (i = 0; i < FFP_ARRAY_COUNT; i++) {
                if (!snap->data[i] || sizes[i] == 0) continue;
                es3_functions.glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)offs[i],
                                              (GLsizeiptr)sizes[i], snap->data[i]);
                free(snap->data[i]);
                snap->data[i] = NULL;
                snap->ptr[i].ptr = (const void*)(uintptr_t)offs[i];
                snap->ptr[i].buffer = vbo;
            }
            if ((GLuint)prev != vbo) es3_functions.glBindBuffer(GL_ARRAY_BUFFER, prev);
            snap->vbo = vbo;
        }
    }
    return snap;
}

void ffp_replay_snap_draw(ffp_context_t* c, const ffp_arraysnap_t* snap, GLenum mode, GLsizei count) {
    ffp_pointer_t saved[FFP_ARRAY_COUNT];
    int i;
    if (!snap || count <= 0) return;
    for (i = 0; i < FFP_ARRAY_COUNT; i++) saved[i] = *ffp_state_array_slot(&c->state, i);
    for (i = 0; i < FFP_ARRAY_COUNT; i++) *ffp_state_array_slot(&c->state, i) = snap->ptr[i];
    ffp_draw_count++;
    ffp_entry = "displaylist";
    ffp_entry_mode = mode;
    ffp_entry_count = count;
    ffp_begin_draw(c, true);
    if (c->program != 0) ffp_issue(mode, count, false, 0, NULL, 0, 0);
    ffp_end_draw();
    for (i = 0; i < FFP_ARRAY_COUNT; i++) *ffp_state_array_slot(&c->state, i) = saved[i];
}

void glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    ffp_context_t* c = FFP;
    ffp_draw_count++;
    ffp_entry = "arrays";
    ffp_entry_mode = mode;
    ffp_entry_count = count;
    /* Sample the whole session, not just the first few startup draws, so
     * terrain and HUD passes show up too. */
    if (ffp_trace_on() && (trace_draws_left > 0 || ffp_draw_count % 50 == 0)) {
        if (trace_draws_left > 0) trace_draws_left--;
        ffp_pointer_t* tc = c ? &c->state.texcoord_array[0] : NULL;
        FFP_TRACE("LTW-FFP: draw#%lu mode=0x%04x first=%d count=%d ff=%d prog=%u lit=%d en=%d/%d/%d",
                  ffp_draw_count, mode, first, count, c ? c->ff_in_use : -1, c ? c->program : 0,
                  c ? c->state.lighting : -1,
                  c ? c->state.vertex_array.enabled : -1,
                  c ? c->state.color_array.enabled : -1,
                  tc ? tc->enabled : -1);
        if (tc)
            FFP_TRACE(" | tc0 set=%d size=%d type=0x%04x stride=%d off=%d buf=%u | tcXform diag=%g,%g,%g,%g",
                      tc->set, tc->size, tc->type, tc->stride, (int)(long)tc->ptr, tc->buffer,
                      c->state.texture[0][0], c->state.texture[0][5],
                      c->state.texture[0][10], c->state.texture[0][15]);
        FFP_TRACE("\n");
    }
    if (c && c->recording) {
        ffp_arraysnap_t* snap = ffp_capture_arrays(c, first, count);
        ffp_record_full(c, 90, (int)mode, (int)count, 0, 0, 0, 0, snap, NULL, 0);
        return;
    }
    if (!c || !c->ff_in_use) {
        es3_functions.glDrawArrays(mode, first, count);
        ffp_trace_glerror(mode, count);
        return;
    }
    ffp_begin_draw(c, true);
    if (c->program != 0) {
        ffp_issue(mode, count, false, 0, NULL, first, 0);
    }
    ffp_end_draw();
}

void glDrawElements(GLenum mode, GLsizei count, GLenum type, const GLvoid* indices) {
    ffp_context_t* c = FFP;
    ffp_draw_count++;
    ffp_entry = "elements";
    ffp_entry_mode = mode;
    ffp_entry_count = count;
    if (!c || !c->ff_in_use) { es3_functions.glDrawElements(mode, count, type, indices); return; }
    ffp_begin_draw(c, true);
    if (c->program != 0) ffp_issue(mode, count, true, type, indices, 0, 0);
    ffp_end_draw();
}

void glDrawRangeElements(GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const GLvoid* indices) {
    ffp_context_t* c = FFP;
    ffp_draw_count++;
    ffp_entry = "rangeelem";
    ffp_entry_mode = mode;
    ffp_entry_count = count;
    if (!c || !c->ff_in_use) { es3_functions.glDrawRangeElements(mode, start, end, count, type, indices); return; }
    ffp_begin_draw(c, true);
    if (c->program != 0) ffp_issue(mode, count, true, type, indices, 0, 0);
    ffp_end_draw();
}

bool ffp_draw_active(void) {
    ffp_context_t* c = FFP;
    return c != NULL && c->ff_in_use;
}

bool ffp_handle_draw_elements_base_vertex(GLenum mode, GLsizei count, GLenum type, const void* indices, GLint basevertex) {
    ffp_context_t* c = FFP;
    ffp_draw_count++;
    ffp_entry = "basevertex";
    ffp_entry_mode = mode;
    ffp_entry_count = count;
    if (!c || !c->ff_in_use) return false;
    ffp_begin_draw(c, true);
    if (c->program != 0) ffp_issue(mode, count, true, type, indices, 0, basevertex);
    ffp_end_draw();
    return true;
}
