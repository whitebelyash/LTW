#include "ffp_internal.h"

/* ------------------------------------------------------------------------- */
/* Client arrays                                                             */
/* ------------------------------------------------------------------------- */

void glClientActiveTexture(GLenum texture) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) {
        c->rec_client_active_texture = texture;
        ffp_record(c, 71, (int)texture, 0, 0, NULL, 0);
        return;
    }
    c->state.client_active_texture = texture;
}

/* Records a client array. The pointer is a byte offset into the array buffer
 * that is bound right now, so that buffer has to be captured alongside it.
 * Offset zero is a perfectly valid offset, which is why "set" is tracked
 * separately: a null pointer with no buffer bound means no array at all,
 * while a null pointer with a buffer bound is the start of that buffer. */
static void ffp_set_pointer(ffp_pointer_t* a, GLint size, GLenum type, GLsizei stride, const void* ptr) {
    a->size = size; a->type = type;
    a->stride = stride; a->ptr = ptr;
    a->buffer = current_context ? current_context->bound_buffers[0] : 0;
    a->set = (a->buffer != 0) || (ptr != NULL);
}

static void ffp_record_pointer(ffp_context_t* c, int kind, GLint size, GLenum type,
                               GLsizei stride, const void* ptr) {
    ffp_pointer_t* a = &c->rec_arrays[kind];
    a->size = size; a->type = type;
    a->stride = stride; a->ptr = ptr;
    a->buffer = current_context ? current_context->bound_buffers[0] : 0;
    a->set = (a->buffer != 0) || (ptr != NULL);
    ffp_record_full(c, 3, kind, size, (int)type, stride, (uintptr_t)ptr, a->buffer, NULL, NULL, 0);
}

void glVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid* pointer) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record_pointer(c, 0, size, type, stride, pointer); return; }
    ffp_set_pointer(&c->state.vertex_array, size, type, stride, pointer);
}
void glNormalPointer(GLenum type, GLsizei stride, const GLvoid* pointer) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record_pointer(c, 1, 3, type, stride, pointer); return; }
    ffp_set_pointer(&c->state.normal_array, 3, type, stride, pointer);
}
void glColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid* pointer) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record_pointer(c, 2, size, type, stride, pointer); return; }
    ffp_set_pointer(&c->state.color_array, size, type, stride, pointer);
}
void glSecondaryColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid* pointer) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record_pointer(c, 3, size, type, stride, pointer); return; }
    ffp_set_pointer(&c->state.secondary_array, size, type, stride, pointer);
}
void glFogCoordPointer(GLenum type, GLsizei stride, const GLvoid* pointer) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record_pointer(c, 4, 1, type, stride, pointer); return; }
    ffp_set_pointer(&c->state.fog_array, 1, type, stride, pointer);
}
void glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid* pointer) {
    ffp_context_t* c = ffp_ensure();
    int u;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) {
        u = c->rec_client_active_texture - GL_TEXTURE0;
        if (u < 0 || u >= FFP_MAX_TEX) u = 0;
        ffp_record_pointer(c, 5 + u, size, type, stride, pointer);
        return;
    }
    u = c->state.client_active_texture - GL_TEXTURE0;
    if (u < 0 || u >= FFP_MAX_TEX) u = 0;
    ffp_set_pointer(&c->state.texcoord_array[u], size, type, stride, pointer);
}

static void ffp_set_client_array_enabled(int which, bool enabled) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    switch (which) {
        case 0: c->state.vertex_array.enabled = enabled; break;
        case 1: c->state.normal_array.enabled = enabled; break;
        case 2: c->state.color_array.enabled = enabled; break;
        case 3: c->state.secondary_array.enabled = enabled; break;
        case 4: c->state.fog_array.enabled = enabled; break;
        default: {
            int u = c->state.client_active_texture - GL_TEXTURE0;
            if (u < 0 || u >= FFP_MAX_TEX) u = 0;
            c->state.texcoord_array[u].enabled = enabled;
            break;
        }
    }
}

static int ffp_client_array_kind(ffp_context_t* c, GLenum array, bool recording) {
    switch (array) {
        case GL_VERTEX_ARRAY: return 0;
        case GL_NORMAL_ARRAY: return 1;
        case GL_COLOR_ARRAY: return 2;
        case GL_SECONDARY_COLOR_ARRAY: return 3;
        case GL_FOG_COORD_ARRAY: return 4;
        case GL_TEXTURE_COORD_ARRAY: {
            int u = ((recording ? c->rec_client_active_texture : c->state.client_active_texture) - GL_TEXTURE0);
            if (u < 0 || u >= FFP_MAX_TEX) u = 0;
            return 5 + u;
        }
        default: return -1;
    }
}

void glEnableClientState(GLenum array) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) {
        int kind = ffp_client_array_kind(c, array, true);
        if (kind >= 0) c->rec_arrays[kind].enabled = true;
        ffp_record(c, 2, (int)array, 1, 0, NULL, 0);
        return;
    }
    switch (array) {
        case GL_VERTEX_ARRAY: ffp_set_client_array_enabled(0, true); break;
        case GL_NORMAL_ARRAY: ffp_set_client_array_enabled(1, true); break;
        case GL_COLOR_ARRAY: ffp_set_client_array_enabled(2, true); break;
        case GL_SECONDARY_COLOR_ARRAY: ffp_set_client_array_enabled(3, true); break;
        case GL_FOG_COORD_ARRAY: ffp_set_client_array_enabled(4, true); break;
        case GL_TEXTURE_COORD_ARRAY: ffp_set_client_array_enabled(5, true); break;
        default: break;
    }
}

void glDisableClientState(GLenum array) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) {
        int kind = ffp_client_array_kind(c, array, true);
        if (kind >= 0) c->rec_arrays[kind].enabled = false;
        ffp_record(c, 2, (int)array, 0, 0, NULL, 0);
        return;
    }
    switch (array) {
        case GL_VERTEX_ARRAY: ffp_set_client_array_enabled(0, false); break;
        case GL_NORMAL_ARRAY: ffp_set_client_array_enabled(1, false); break;
        case GL_COLOR_ARRAY: ffp_set_client_array_enabled(2, false); break;
        case GL_SECONDARY_COLOR_ARRAY: ffp_set_client_array_enabled(3, false); break;
        case GL_FOG_COORD_ARRAY: ffp_set_client_array_enabled(4, false); break;
        case GL_TEXTURE_COORD_ARRAY: ffp_set_client_array_enabled(5, false); break;
        default: break;
    }
}

void glGetPointerv(GLenum pname, void** params) {
    ffp_context_t* c = FFP;
    if (!c || !params) return;
    switch (pname) {
        case GL_VERTEX_ARRAY_POINTER: *params = (void*)c->state.vertex_array.ptr; break;
        case GL_NORMAL_ARRAY_POINTER: *params = (void*)c->state.normal_array.ptr; break;
        case GL_COLOR_ARRAY_POINTER: *params = (void*)c->state.color_array.ptr; break;
        case GL_SECONDARY_COLOR_ARRAY_POINTER: *params = (void*)c->state.secondary_array.ptr; break;
        case GL_FOG_COORD_ARRAY_POINTER: *params = (void*)c->state.fog_array.ptr; break;
        case GL_TEXTURE_COORD_ARRAY_POINTER: {
            int u = c->state.client_active_texture - GL_TEXTURE0;
            if (u < 0 || u >= FFP_MAX_TEX) u = 0;
            *params = (void*)c->state.texcoord_array[u].ptr;
            break;
        }
        default: *params = NULL; break;
    }
}

static void ffp_fetch(GLenum type, const void* base, GLsizei stride, GLint index, int comps, float* out, bool normalized) {
    const unsigned char* p;
    int tight = (stride == 0);
    int c;
    if (!base || comps <= 0) return;
    for (c = 0; c < comps; c++) out[c] = 0.0f;
    if (comps == 4) out[3] = 1.0f;
    switch (type) {
        case GL_FLOAT: {
            int es = 4;
            p = (const unsigned char*)base + (tight ? (size_t)index * comps * es : (size_t)index * stride);
            for (c = 0; c < comps; c++) out[c] = ((const float*)p)[c];
            break;
        }
        case GL_DOUBLE: {
            p = (const unsigned char*)base + (tight ? (size_t)index * comps * 8 : (size_t)index * stride);
            for (c = 0; c < comps; c++) out[c] = (float)((const GLdouble*)p)[c];
            break;
        }
        case GL_BYTE: {
            p = (const unsigned char*)base + (tight ? (size_t)index * comps : (size_t)index * stride);
            for (c = 0; c < comps; c++) {
                float v = (float)((const GLbyte*)p)[c];
                out[c] = normalized ? (v < 0 ? v / 128.0f : v / 127.0f) : v;
            }
            break;
        }
        case GL_UNSIGNED_BYTE: {
            p = (const unsigned char*)base + (tight ? (size_t)index * comps : (size_t)index * stride);
            for (c = 0; c < comps; c++) out[c] = normalized ? ((const GLubyte*)p)[c] / 255.0f : (float)((const GLubyte*)p)[c];
            break;
        }
        case GL_SHORT: {
            p = (const unsigned char*)base + (tight ? (size_t)index * comps * 2 : (size_t)index * stride);
            for (c = 0; c < comps; c++) {
                float v = (float)((const GLshort*)p)[c];
                out[c] = normalized ? (v < 0 ? v / 32768.0f : v / 32767.0f) : v;
            }
            break;
        }
        case GL_UNSIGNED_SHORT: {
            p = (const unsigned char*)base + (tight ? (size_t)index * comps * 2 : (size_t)index * stride);
            for (c = 0; c < comps; c++) out[c] = normalized ? ((const GLushort*)p)[c] / 65535.0f : (float)((const GLushort*)p)[c];
            break;
        }
        case GL_INT: {
            p = (const unsigned char*)base + (tight ? (size_t)index * comps * 4 : (size_t)index * stride);
            for (c = 0; c < comps; c++) {
                double v = (double)((const GLint*)p)[c];
                out[c] = normalized ? (float)(v < 0 ? v / 2147483648.0 : v / 2147483647.0) : (float)v;
            }
            break;
        }
        case GL_UNSIGNED_INT: {
            p = (const unsigned char*)base + (tight ? (size_t)index * comps * 4 : (size_t)index * stride);
            for (c = 0; c < comps; c++) out[c] = normalized ? ((const GLuint*)p)[c] / 4294967295.0f : (float)((const GLuint*)p)[c];
            break;
        }
        default: break;
    }
}

static bool ffp_fetch_pointer(const ffp_pointer_t* a, GLsizei index, int comps, float* out, bool normalized) {
    if (!a->enabled || !a->set) return false;
    if (a->buffer == 0) {
        ffp_fetch(a->type, a->ptr, a->stride, index, comps, out, normalized);
        return true;
    }
    {
        GLint prev = current_context ? (GLint)current_context->bound_buffers[0] : 0;
        GLint size = 0;
        bool ok = false;
        int elem_size = ffp_type_size(a->type) * comps;
        const unsigned char* map;
        es3_functions.glBindBuffer(GL_ARRAY_BUFFER, a->buffer);
        es3_functions.glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &size);
        if (size > 0 && elem_size > 0) {
            map = es3_functions.glMapBufferRange(GL_ARRAY_BUFFER, 0, size, GL_MAP_READ_BIT);
            if (map) {
                size_t stride = a->stride ? (size_t)a->stride : (size_t)elem_size;
                size_t off = (uintptr_t)a->ptr + (size_t)index * stride;
                if (off + (size_t)elem_size <= (size_t)size) {
                    ffp_fetch(a->type, map + off, a->stride, 0, comps, out, normalized);
                    ok = true;
                }
                es3_functions.glUnmapBuffer(GL_ARRAY_BUFFER);
            }
        }
        if ((GLuint)prev != a->buffer) es3_functions.glBindBuffer(GL_ARRAY_BUFFER, (GLuint)prev);
        return ok;
    }
}

void glArrayElement(GLint i) {
    ffp_context_t* c = FFP;
    ffp_state_t* s;
    float p[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    float tmp[4];
    int u;
    if (!c) return;
    FFP_MARK(c);
    s = &c->state;
    if (ffp_fetch_pointer(&s->vertex_array, i, s->vertex_array.size, p, false)) {
        if (s->vertex_array.size < 3) p[2] = 0.0f;
        if (s->vertex_array.size < 4) p[3] = 1.0f;
    }
    if (ffp_fetch_pointer(&s->normal_array, i, 3, tmp, true)) {
        s->current_normal[0] = tmp[0]; s->current_normal[1] = tmp[1]; s->current_normal[2] = tmp[2];
    }
    if (ffp_fetch_pointer(&s->color_array, i, s->color_array.size, tmp, true)) {
        if (s->color_array.size < 4) tmp[3] = 1.0f;
        s->current_color[0] = tmp[0]; s->current_color[1] = tmp[1]; s->current_color[2] = tmp[2]; s->current_color[3] = tmp[3];
    }
    if (ffp_fetch_pointer(&s->secondary_array, i, 3, tmp, true)) {
        s->current_secondary[0] = tmp[0]; s->current_secondary[1] = tmp[1]; s->current_secondary[2] = tmp[2];
    }
    if (ffp_fetch_pointer(&s->fog_array, i, 1, tmp, false)) {
        s->current_fogcoord = tmp[0];
    }
    for (u = 0; u < FFP_MAX_TEX; u++) {
        if (ffp_fetch_pointer(&s->texcoord_array[u], i, s->texcoord_array[u].size, tmp, false)) {
            if (s->texcoord_array[u].size < 4) tmp[3] = 1.0f;
            s->current_texcoord[u][0] = tmp[0]; s->current_texcoord[u][1] = tmp[1];
            s->current_texcoord[u][2] = tmp[2]; s->current_texcoord[u][3] = tmp[3];
        }
    }
    ffp_imm_push(c, p);
}
