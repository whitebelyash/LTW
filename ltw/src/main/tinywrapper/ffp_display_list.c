#include "ffp_internal.h"

static void ffp_snap_free(ffp_arraysnap_t* snap, bool delete_gpu) {
    int i;
    if (!snap) return;
    if (delete_gpu && snap->vbo != 0 && current_context) {
        es3_functions.glDeleteBuffers(1, &snap->vbo);
        snap->vbo = 0;
    }
    for (i = 0; i < FFP_ARRAY_COUNT; i++) {
        free(snap->data[i]);
        snap->data[i] = NULL;
    }
}

static void ffp_cmd_cleanup(ffp_cmd_t* cmd, bool delete_gpu) {
    if (cmd->op == 90 && cmd->snap) {
        ffp_snap_free((ffp_arraysnap_t*)cmd->snap, delete_gpu);
        free(cmd->snap);
        cmd->snap = NULL;
    }
}

void ffp_dlist_clear(ffp_dlist_t* dl, bool delete_gpu) {
    int i;
    if (!dl) return;
    if (dl->cmds) {
        for (i = 0; i < dl->count; i++) ffp_cmd_cleanup(&dl->cmds[i], delete_gpu);
        free(dl->cmds);
    }
    memset(dl, 0, sizeof(*dl));
}

/* ------------------------------------------------------------------------- */
/* Display list recording                                                    */
/* ------------------------------------------------------------------------- */

static void ffp_exec_cmd(ffp_context_t* c, const ffp_cmd_t* cmd);

void ffp_record_full(ffp_context_t* c, int op, int i0, int i1, int i2, int i3,
                            uintptr_t uptr, GLuint buf, void* snap,
                            const float* f, int nf) {
    ffp_dlist_t* dl;
    ffp_cmd_t* cmd;
    if (!c || !c->recording || c->record_list < 0) {
        if (snap) { ffp_snap_free((ffp_arraysnap_t*)snap, true); free(snap); }
        return;
    }
    if (c->record_list >= c->dlists_capacity) {
        int newcap = c->dlists_capacity ? c->dlists_capacity * 2 : 64;
        while (c->record_list >= newcap) newcap *= 2;
        ffp_dlist_t* nd = realloc(c->dlists, sizeof(ffp_dlist_t) * newcap);
        if (!nd) {
            if (snap) { ffp_snap_free((ffp_arraysnap_t*)snap, true); free(snap); }
            return;
        }
        memset(nd + c->dlists_capacity, 0, sizeof(ffp_dlist_t) * (newcap - c->dlists_capacity));
        c->dlists = nd;
        c->dlists_capacity = newcap;
    }
    dl = &c->dlists[c->record_list];
    dl->used = true;
    if (dl->count >= dl->capacity) {
        int newcap = dl->capacity ? dl->capacity * 2 : 32;
        ffp_cmd_t* nc = realloc(dl->cmds, sizeof(ffp_cmd_t) * newcap);
        if (!nc) {
            if (snap) { ffp_snap_free((ffp_arraysnap_t*)snap, true); free(snap); }
            return;
        }
        dl->cmds = nc;
        dl->capacity = newcap;
    }
    cmd = &dl->cmds[dl->count++];
    memset(cmd, 0, sizeof(*cmd));
    cmd->op = op;
    cmd->i0 = i0;
    cmd->i1 = i1;
    cmd->i2 = i2;
    cmd->i3 = i3;
    cmd->uptr = uptr;
    cmd->buf = buf;
    cmd->snap = snap;
    if (nf > 16) nf = 16;
    if (f) memcpy(cmd->f, f, sizeof(float) * nf);
    if (c->record_execute) {
        bool saved_recording = c->recording;
        int saved_list = c->record_list;
        c->recording = false;
        c->record_list = -1;
        ffp_exec_cmd(c, cmd);
        c->recording = saved_recording;
        c->record_list = saved_list;
    }
}

void ffp_record(ffp_context_t* c, int op, int i0, int i1, int i2, const float* f, int nf) {
    ffp_record_full(c, op, i0, i1, i2, 0, 0, 0, NULL, f, nf);
}

static void ffp_replay(ffp_context_t* c, int list);

/* ------------------------------------------------------------------------- */
/* Display lists                                                             */
/* ------------------------------------------------------------------------- */

static GLuint g_next_list = 1;

GLuint glGenLists(GLsizei range) {
    GLuint base = g_next_list;
    g_next_list += range;
    return base;
}

void glDeleteLists(GLuint list, GLsizei range) {
    ffp_context_t* c = FFP;
    int i;
    if (!c) return;
    for (i = 0; i < range; i++) {
        int id = (int)list + i;
        if (id >= 0 && id < c->dlists_capacity) {
            ffp_dlist_clear(&c->dlists[id], true);
        }
    }
}

GLboolean glIsList(GLuint list) {
    ffp_context_t* c = FFP;
    if (!c || (int)list < 0 || (int)list >= c->dlists_capacity) return GL_FALSE;
    return c->dlists[list].used ? GL_TRUE : GL_FALSE;
}

void glNewList(GLuint list, GLenum mode) {
    ffp_context_t* c = ffp_ensure();
    int id = (int)list;
    if (!c || id <= 0) return;
    FFP_MARK(c);
    if (id >= c->dlists_capacity) {
        int newcap = c->dlists_capacity ? c->dlists_capacity * 2 : 64;
        while (id >= newcap) newcap *= 2;
        ffp_dlist_t* nd = realloc(c->dlists, sizeof(ffp_dlist_t) * newcap);
        if (!nd) return;
        memset(nd + c->dlists_capacity, 0, sizeof(ffp_dlist_t) * (newcap - c->dlists_capacity));
        c->dlists = nd;
        c->dlists_capacity = newcap;
    }
    ffp_dlist_clear(&c->dlists[id], true);
    c->dlists[id].used = true;
    c->dlists[id].count = 0;
    {
        int i;
        for (i = 0; i < FFP_ARRAY_COUNT; i++)
            c->rec_arrays[i] = *ffp_state_array_slot(&c->state, i);
        c->rec_client_active_texture = c->state.client_active_texture;
    }
    c->recording = true;
    c->record_execute = (mode == GL_COMPILE_AND_EXECUTE);
    c->record_list = id;
}

void glEndList(void) {
    ffp_context_t* c = FFP;
    if (!c) return;
    c->recording = false;
    c->record_execute = false;
    c->record_list = -1;
}

static void ffp_exec_cmd(ffp_context_t* c, const ffp_cmd_t* cmd) {
    switch (cmd->op) {
        case 1: ffp_handle_enable((GLenum)cmd->i0, (GLboolean)cmd->f[0]); break;
        case 2: if (cmd->i1) glEnableClientState((GLenum)cmd->i0); else glDisableClientState((GLenum)cmd->i0); break;
        case 3: {
            ffp_pointer_t* a = ffp_state_array_slot(&c->state, cmd->i0);
            if (a) {
                a->size = cmd->i1;
                a->type = (GLenum)cmd->i2;
                a->stride = cmd->i3;
                a->ptr = (const void*)cmd->uptr;
                a->buffer = cmd->buf;
                a->set = (a->buffer != 0) || (a->ptr != NULL);
            }
            break;
        }
        case 90: ffp_replay_snap_draw(c, (const ffp_arraysnap_t*)cmd->snap, (GLenum)cmd->i0, cmd->i1); break;
        case 10: glMatrixMode((GLenum)cmd->i0); break;
        case 11: glLoadIdentity(); break;
        case 12: glLoadMatrixf(cmd->f); break;
        case 13: glMultMatrixf(cmd->f); break;
        case 14: glPushMatrix(); break;
        case 15: glPopMatrix(); break;
        case 16: glOrtho(cmd->f[0], cmd->f[1], cmd->f[2], cmd->f[3], cmd->f[4], cmd->f[5]); break;
        case 17: glFrustum(cmd->f[0], cmd->f[1], cmd->f[2], cmd->f[3], cmd->f[4], cmd->f[5]); break;
        case 18: glTranslatef(cmd->f[0], cmd->f[1], cmd->f[2]); break;
        case 19: glScalef(cmd->f[0], cmd->f[1], cmd->f[2]); break;
        case 20: glRotatef(cmd->f[0], cmd->f[1], cmd->f[2], cmd->f[3]); break;
        case 30: glBegin((GLenum)cmd->i0); break;
        case 31: glEnd(); break;
        case 40: ffp_vertex4(cmd->f[0], cmd->f[1], cmd->f[2], cmd->f[3]); break;
        case 50: ffp_set_color4(cmd->f[0], cmd->f[1], cmd->f[2], cmd->f[3]); break;
        case 51: ffp_set_normal3(cmd->f[0], cmd->f[1], cmd->f[2]); break;
        case 52: ffp_set_texcoord(cmd->i0, cmd->f[0], cmd->f[1], cmd->f[2], cmd->f[3]); break;
        case 53: glSecondaryColor3f(cmd->f[0], cmd->f[1], cmd->f[2]); break;
        case 54: glFogCoordf(cmd->f[0]); break;
        case 60: ffp_light_common((GLenum)cmd->i0, (GLenum)cmd->i1, cmd->f); break;
        case 61: ffp_light_model_common((GLenum)cmd->i0, cmd->f); break;
        case 62: ffp_material_common((GLenum)cmd->i0, (GLenum)cmd->i1, cmd->f); break;
        case 63: glColorMaterial((GLenum)cmd->i0, (GLenum)cmd->i1); break;
        case 64: glShadeModel((GLenum)cmd->i0); break;
        case 65: ffp_texenv_common((GLenum)cmd->i0, (GLenum)cmd->i1, cmd->f); break;
        case 66: ffp_texgen_common((GLenum)cmd->i0, (GLenum)cmd->i1, cmd->f); break;
        case 67: glAlphaFunc((GLenum)cmd->i0, cmd->f[0]); break;
        case 68: ffp_fog_common((GLenum)cmd->i0, cmd->f); break;
        case 69: { GLdouble eq[4]; eq[0] = cmd->f[0]; eq[1] = cmd->f[1]; eq[2] = cmd->f[2]; eq[3] = cmd->f[3]; glClipPlane((GLenum)cmd->i0, eq); break; }
        case 70: glActiveTexture((GLenum)cmd->i0); break;
        case 71: glClientActiveTexture((GLenum)cmd->i0); break;
        case 72: ffp_push_state(c, false); break;
        case 73: ffp_pop_state(c, false); FFP_DIRTY(c, FFP_U_ALL); break;
        case 74: ffp_push_state(c, true); break;
        case 75: ffp_pop_state(c, true); FFP_DIRTY(c, FFP_U_ALL); break;
        case 76: c->list_base = (GLuint)cmd->i0; break;
        case 80: glCallList((GLuint)cmd->i0); break;
        case 81: glPushMatrix(); break;
        case 82: glPopMatrix(); break;
        default: break;
    }
    (void)c;
}

static void ffp_replay(ffp_context_t* c, int list) {
    ffp_dlist_t* dl;
    int i;
    bool saved = c->recording;
    bool saved_exec = c->record_execute;
    int saved_list = c->record_list;
    if (list < 0 || list >= c->dlists_capacity) return;
    dl = &c->dlists[list];
    if (!dl->used) return;
    c->recording = false;
    c->record_execute = false;
    c->record_list = -1;
    for (i = 0; i < dl->count; i++) {
        ffp_exec_cmd(c, &dl->cmds[i]);
    }
    c->recording = saved;
    c->record_execute = saved_exec;
    c->record_list = saved_list;
}

void glCallList(GLuint list) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record(c, 80, (int)list, 0, 0, NULL, 0); return; }
    ffp_replay(c, (int)list);
}

void glCallLists(GLsizei n, GLenum type, const GLvoid* lists) {
    ffp_context_t* c = FFP;
    GLuint base = c ? c->list_base : 0;
    int i;
    for (i = 0; i < n; i++) {
        GLuint id;
        switch (type) {
            case GL_BYTE: id = (GLuint)((const GLbyte*)lists)[i]; break;
            case GL_UNSIGNED_BYTE: id = ((const GLubyte*)lists)[i]; break;
            case GL_SHORT: id = (GLuint)((const GLshort*)lists)[i]; break;
            case GL_UNSIGNED_SHORT: id = ((const GLushort*)lists)[i]; break;
            case GL_INT: id = (GLuint)((const GLint*)lists)[i]; break;
            case GL_UNSIGNED_INT: id = ((const GLuint*)lists)[i]; break;
            case GL_FLOAT: id = (GLuint)((const GLfloat*)lists)[i]; break;
            default: id = 0; break;
        }
        glCallList(base + id);
    }
}

void glListBase(GLuint base) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 76, (int)base, 0, 0, NULL, 0); return; }
    c->list_base = base;
}
