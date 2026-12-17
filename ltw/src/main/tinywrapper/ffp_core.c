#include "ffp_internal.h"

ffp_pointer_t* ffp_state_array_slot(ffp_state_t* s, int kind) {
    if (kind == 0) return &s->vertex_array;
    if (kind == 1) return &s->normal_array;
    if (kind == 2) return &s->color_array;
    if (kind == 3) return &s->secondary_array;
    if (kind == 4) return &s->fog_array;
    if (kind >= 5 && kind < FFP_ARRAY_COUNT) return &s->texcoord_array[kind - 5];
    return NULL;
}

void ffp_context_init(void* ctxptr) {
    context_t* ctx = (context_t*)ctxptr;
    if (!ctx) return;
    if (ctx->ffp != NULL) return;
    {
        ffp_context_t* c = calloc(1, sizeof(ffp_context_t));
        if (!c) return;
        ffp_state_default(&c->state);
        c->uniform_dirty = FFP_U_ALL;
        c->uniform_program = 0;
        ctx->ffp = c;
    }
}

ffp_context_t* ffp_ensure(void) {
    if (!current_context) return NULL;
    if (current_context->ffp == NULL) ffp_context_init(current_context);
    return (ffp_context_t*)current_context->ffp;
}

void ffp_context_free(void* ptr) {
    ffp_context_t* c = (ffp_context_t*)ptr;
    int i;
    if (!c) return;
    /* The EGL context is already gone at this point, so GPU objects (the
     * program and buffers) are released with it. Only free CPU memory here. */
    if (c->imm_verts) free(c->imm_verts);
    if (c->idx_scratch) free(c->idx_scratch);
    if (c->attrib_stack) free(c->attrib_stack);
    if (c->client_stack) free(c->client_stack);
    if (c->dlists) {
        for (i = 0; i < c->dlists_capacity; i++) ffp_dlist_clear(&c->dlists[i], false);
        free(c->dlists);
    }
    free(c);
}

static bool ffp_is_ff_cap(GLenum cap) {
    if (cap >= GL_LIGHT0 && cap < GL_LIGHT0 + FFP_MAX_LIGHTS) return true;
    if (cap >= GL_CLIP_PLANE0 && cap < GL_CLIP_PLANE0 + FFP_MAX_CLIP) return true;
    switch (cap) {
        case GL_LIGHTING:
        case GL_COLOR_MATERIAL:
        case GL_FOG:
        case GL_ALPHA_TEST:
        case GL_NORMALIZE:
        case GL_RESCALE_NORMAL:
        case GL_TEXTURE_2D:
        case GL_TEXTURE_CUBE_MAP:
        case GL_TEXTURE_GEN_S:
        case GL_TEXTURE_GEN_T:
        case GL_TEXTURE_GEN_R:
        case GL_TEXTURE_GEN_Q:
        case GL_COLOR_SUM:
        case GL_LINE_SMOOTH:
        case GL_POLYGON_SMOOTH:
        case GL_POLYGON_STIPPLE:
            return true;
        default:
            return false;
    }
}

bool ffp_handle_enable(GLenum cap, GLboolean enable) {
    ffp_context_t* c = FFP;
    ffp_state_t* s;
    if (!ffp_is_ff_cap(cap)) return false;
    if (!c) return true; /* swallow FF caps when no context: nothing to forward */
    if (c->recording) {
        float f[1] = { (float)enable };
        ffp_record(c, 1, (int)cap, 0, 0, f, 1);
        return true;
    }
    s = &c->state;
    {
        uint32_t bits = 0;
        if (cap >= GL_LIGHT0 && cap < GL_LIGHT0 + FFP_MAX_LIGHTS) bits = FFP_U_LIGHTING;
        else if (cap >= GL_CLIP_PLANE0 && cap < GL_CLIP_PLANE0 + FFP_MAX_CLIP) bits = FFP_U_CLIP;
        else switch (cap) {
            case GL_LIGHTING:
            case GL_COLOR_MATERIAL:
            case GL_COLOR_SUM: bits = FFP_U_LIGHTING; break;
            case GL_FOG: bits = FFP_U_FOG; break;
            case GL_ALPHA_TEST: bits = FFP_U_ALPHA; break;
            case GL_NORMALIZE:
            case GL_RESCALE_NORMAL: bits = FFP_U_NORMALIZE; break;
            case GL_TEXTURE_2D:
            case GL_TEXTURE_CUBE_MAP:
            case GL_TEXTURE_GEN_S:
            case GL_TEXTURE_GEN_T:
            case GL_TEXTURE_GEN_R:
            case GL_TEXTURE_GEN_Q: bits = FFP_U_TEXENV; break;
            default: break;
        }
        if (bits) FFP_DIRTY(c, bits);
    }
    if (cap >= GL_LIGHT0 && cap < GL_LIGHT0 + FFP_MAX_LIGHTS) {
        s->light.enabled[cap - GL_LIGHT0] = enable ? 1 : 0;
    } else if (cap >= GL_CLIP_PLANE0 && cap < GL_CLIP_PLANE0 + FFP_MAX_CLIP) {
        s->clip_enabled[cap - GL_CLIP_PLANE0] = enable ? 1 : 0;
    } else {
        switch (cap) {
            case GL_LIGHTING: s->lighting = enable; break;
            case GL_COLOR_MATERIAL: s->color_material = enable; break;
            case GL_FOG: s->fog_enabled = enable; break;
            case GL_ALPHA_TEST: s->alpha_test = enable; break;
            case GL_NORMALIZE: s->normalize = enable; break;
            case GL_RESCALE_NORMAL: s->rescale_normal = enable; break;
            case GL_COLOR_SUM: s->color_sum = enable; break;
            case GL_TEXTURE_2D: {
                int u = s->active_texture - GL_TEXTURE0;
                if (u >= 0 && u < FFP_MAX_TEX) { s->tex.enabled[u] = enable; s->tex.target[u] = 0; }
                break;
            }
            case GL_TEXTURE_CUBE_MAP: {
                int u = s->active_texture - GL_TEXTURE0;
                if (u >= 0 && u < FFP_MAX_TEX) { s->tex.enabled[u] = enable; s->tex.target[u] = enable ? 1 : 0; }
                break;
            }
            case GL_TEXTURE_GEN_S:
            case GL_TEXTURE_GEN_T:
            case GL_TEXTURE_GEN_R:
            case GL_TEXTURE_GEN_Q: {
                int u = s->active_texture - GL_TEXTURE0;
                int comp = (cap == GL_TEXTURE_GEN_S) ? 0 : (cap == GL_TEXTURE_GEN_T) ? 1 : (cap == GL_TEXTURE_GEN_R) ? 2 : 3;
                if (u >= 0 && u < FFP_MAX_TEX) s->tex.gen_enabled[comp][u] = enable ? 1 : 0;
                break;
            }
            case GL_LINE_SMOOTH: s->line_smooth = enable; break;
            case GL_POLYGON_SMOOTH: s->polygon_smooth = enable; break;
            case GL_POLYGON_STIPPLE: s->polygon_stipple = enable; break;
            default: break;
        }
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* Getters                                                                   */
/* ------------------------------------------------------------------------- */

bool ffp_handle_getintegerv(GLenum pname, GLint* data) {
    ffp_context_t* c = FFP;
    ffp_state_t* s;
    if (!c) return false;
    s = &c->state;
    switch (pname) {
        case GL_MATRIX_MODE: *data = s->matrix_mode; return true;
        case GL_MODELVIEW_STACK_DEPTH: *data = s->modelview_top + 1; return true;
        case GL_PROJECTION_STACK_DEPTH: *data = s->projection_top + 1; return true;
        case GL_TEXTURE_STACK_DEPTH: {
            int u = s->active_texture - GL_TEXTURE0;
            if (u < 0 || u >= FFP_MAX_TEX) u = 0;
            *data = s->texture_top[u] + 1;
            return true;
        }
        case GL_MAX_TEXTURE_UNITS: *data = FFP_MAX_TEX; return true;
        case GL_MAX_LIGHTS: *data = FFP_MAX_LIGHTS; return true;
        case GL_MAX_CLIP_PLANES: *data = FFP_MAX_CLIP; return true;
        case GL_MAX_MODELVIEW_STACK_DEPTH: *data = FFP_MAX_MATRIX_STACK; return true;
        case GL_MAX_PROJECTION_STACK_DEPTH: *data = FFP_MAX_MATRIX_STACK; return true;
        case GL_MAX_TEXTURE_STACK_DEPTH: *data = FFP_MAX_MATRIX_STACK; return true;
        case GL_CURRENT_COLOR:
            data[0] = (GLint)(s->current_color[0] * 2147483647.0f);
            data[1] = (GLint)(s->current_color[1] * 2147483647.0f);
            data[2] = (GLint)(s->current_color[2] * 2147483647.0f);
            data[3] = (GLint)(s->current_color[3] * 2147483647.0f);
            return true;
        case GL_LIGHTING: *data = s->lighting; return true;
        case GL_FOG: *data = s->fog_enabled; return true;
        case GL_ALPHA_TEST: *data = s->alpha_test; return true;
        case GL_SHADE_MODEL: *data = s->shade_model; return true;
        case GL_COLOR_MATERIAL: *data = s->color_material; return true;
        case GL_NORMALIZE: *data = s->normalize; return true;
        case GL_ALPHA_TEST_FUNC: *data = s->alpha_func; return true;
        case GL_ALPHA_TEST_REF: *data = (GLint)(s->alpha_ref * 2147483647.0f); return true;
        case GL_FOG_MODE: *data = s->fog_mode; return true;
        case GL_FOG_COORD_SRC: *data = s->fog_coord_src; return true;
        case GL_COLOR_MATERIAL_FACE: *data = s->color_material_face; return true;
        case GL_COLOR_MATERIAL_PARAMETER: *data = s->color_material_mode; return true;
        case GL_ACTIVE_TEXTURE: *data = s->active_texture; return true;
        case GL_CLIENT_ACTIVE_TEXTURE: *data = s->client_active_texture; return true;
        case GL_TEXTURE_BINDING_2D:
        case GL_TEXTURE_BINDING_CUBE_MAP:
            return false; /* let the driver answer */
        case GL_CURRENT_PROGRAM:
            *data = current_context ? (GLint)current_context->program : 0;
            return true;
        default:
            break;
    }
    if (pname >= GL_LIGHT0 && pname < GL_LIGHT0 + FFP_MAX_LIGHTS) {
        *data = s->light.enabled[pname - GL_LIGHT0]; return true;
    }
    if (pname >= GL_CLIP_PLANE0 && pname < GL_CLIP_PLANE0 + FFP_MAX_CLIP) {
        *data = s->clip_enabled[pname - GL_CLIP_PLANE0]; return true;
    }
    return false;
}

bool ffp_handle_getfloatv(GLenum pname, GLfloat* data) {
    ffp_context_t* c = FFP;
    ffp_state_t* s;
    if (!c) return false;
    s = &c->state;
    switch (pname) {
        case GL_CURRENT_COLOR: memcpy(data, s->current_color, sizeof(float) * 4); return true;
        case GL_CURRENT_NORMAL: memcpy(data, s->current_normal, sizeof(float) * 3); return true;
        case GL_CURRENT_TEXTURE_COORDS: {
            int u = s->active_texture - GL_TEXTURE0;
            if (u < 0 || u >= FFP_MAX_TEX) u = 0;
            memcpy(data, s->current_texcoord[u], sizeof(float) * 4);
            return true;
        }
        case GL_MODELVIEW_MATRIX: memcpy(data, s->modelview, sizeof(float) * 16); return true;
        case GL_PROJECTION_MATRIX: memcpy(data, s->projection, sizeof(float) * 16); return true;
        case GL_TEXTURE_MATRIX: {
            int u = s->active_texture - GL_TEXTURE0;
            if (u < 0 || u >= FFP_MAX_TEX) u = 0;
            memcpy(data, s->texture[u], sizeof(float) * 16);
            return true;
        }
        case GL_LIGHT_MODEL_AMBIENT: memcpy(data, s->light.model_ambient, sizeof(float) * 4); return true;
        case GL_LIGHT_MODEL_TWO_SIDE: *data = (GLfloat)s->light.two_side; return true;
        case GL_LIGHT_MODEL_LOCAL_VIEWER: *data = (GLfloat)s->light.local_viewer; return true;
        case GL_FOG_COLOR: memcpy(data, s->fog_color, sizeof(float) * 4); return true;
        case GL_FOG_START: *data = s->fog_start; return true;
        case GL_FOG_END: *data = s->fog_end; return true;
        case GL_FOG_DENSITY: *data = s->fog_density; return true;
        case GL_ALPHA_TEST_REF: *data = s->alpha_ref; return true;
        default: break;
    }
    if (pname >= GL_LIGHT0 && pname < GL_LIGHT0 + FFP_MAX_LIGHTS) {
        int i = pname - GL_LIGHT0;
        data[0] = s->light.enabled[i] ? 1.0f : 0.0f;
        return true;
    }
    return false;
}

bool ffp_handle_getdoublev(GLenum pname, GLdouble* data) {
    GLfloat tmp[16];
    if (!ffp_handle_getfloatv(pname, tmp)) return false;
    {
        int n = 1;
        switch (pname) {
            case GL_CURRENT_COLOR:
            case GL_CURRENT_TEXTURE_COORDS:
            case GL_LIGHT_MODEL_AMBIENT:
            case GL_FOG_COLOR:
                n = 4; break;
            case GL_CURRENT_NORMAL: n = 3; break;
            case GL_MODELVIEW_MATRIX:
            case GL_PROJECTION_MATRIX:
            case GL_TEXTURE_MATRIX:
                n = 16; break;
            default: n = 1; break;
        }
        for (int i = 0; i < n; i++) data[i] = (GLdouble)tmp[i];
    }
    return true;
}

static int ffp_query_count(GLenum pname) {
    switch (pname) {
        case GL_CURRENT_COLOR:
        case GL_CURRENT_TEXTURE_COORDS:
        case GL_LIGHT_MODEL_AMBIENT:
        case GL_FOG_COLOR:
        case GL_VIEWPORT:
        case GL_SCISSOR_BOX:
        case GL_COLOR_CLEAR_VALUE:
            return 4;
        case GL_CURRENT_NORMAL:
            return 3;
        case GL_DEPTH_RANGE:
        case GL_LINE_WIDTH_RANGE:
        case GL_ALIASED_LINE_WIDTH_RANGE:
        case GL_POINT_SIZE_RANGE:
        case GL_MAX_VIEWPORT_DIMS:
            return 2;
        case GL_MODELVIEW_MATRIX:
        case GL_PROJECTION_MATRIX:
        case GL_TEXTURE_MATRIX:
            return 16;
        default:
            return 1;
    }
}

void glGetFloatv(GLenum pname, GLfloat* data) {
    if (!current_context) return;
    if (ffp_handle_getfloatv(pname, data)) return;
    es3_functions.glGetFloatv(pname, data);
}

void glGetDoublev(GLenum pname, GLdouble* data) {
    int n, i;
    GLfloat tmp[16];
    if (!current_context) return;
    if (ffp_handle_getdoublev(pname, data)) return;
    n = ffp_query_count(pname);
    if (n > 16) n = 16;
    es3_functions.glGetFloatv(pname, tmp);
    for (i = 0; i < n; i++) data[i] = (GLdouble)tmp[i];
}

void glGetBooleanv(GLenum pname, GLboolean* data) {
    int n, i;
    GLint tmp[16];
    GLfloat tmpf[16];
    if (!current_context) return;
    if (ffp_handle_getintegerv(pname, tmp)) {
        n = ffp_query_count(pname);
        if (n > 16) n = 16;
        for (i = 0; i < n; i++) data[i] = tmp[i] ? GL_TRUE : GL_FALSE;
        return;
    }
    if (ffp_handle_getfloatv(pname, tmpf)) {
        n = ffp_query_count(pname);
        if (n > 16) n = 16;
        for (i = 0; i < n; i++) data[i] = tmpf[i] != 0.0f ? GL_TRUE : GL_FALSE;
        return;
    }
    es3_functions.glGetBooleanv(pname, data);
}

/* ------------------------------------------------------------------------- */
/* Active texture (tracked so FF state sees the right unit)                   */
/* ------------------------------------------------------------------------- */

void glActiveTexture(GLenum texture) {
    ffp_context_t* c = FFP;
    if (c) {
        if (c->recording) { ffp_record(c, 70, (int)texture, 0, 0, NULL, 0); return; }
        c->state.active_texture = texture;
    }
    es3_functions.glActiveTexture(texture);
}

/* ------------------------------------------------------------------------- */
/* Attribute stack (push/pop)                                                */
/* ------------------------------------------------------------------------- */

void ffp_push_state(ffp_context_t* c, bool client) {
    ffp_state_t** stack;
    int* top;
    int* cap;
    if (client) { stack = &c->client_stack; top = &c->client_stack_top; cap = &c->client_stack_capacity; }
    else { stack = &c->attrib_stack; top = &c->attrib_stack_top; cap = &c->attrib_stack_capacity; }
    if (*top >= *cap) {
        int newcap = *cap ? *cap * 2 : 8;
        ffp_state_t* ns = realloc(*stack, sizeof(ffp_state_t) * newcap);
        if (!ns) return;
        *stack = ns;
        *cap = newcap;
    }
    (*stack)[*top] = c->state;
    (*top)++;
}

void ffp_pop_state(ffp_context_t* c, bool client) {
    ffp_state_t* stack;
    int* top;
    if (client) { stack = c->client_stack; top = &c->client_stack_top; }
    else { stack = c->attrib_stack; top = &c->attrib_stack_top; }
    if (*top <= 0) return;
    (*top)--;
    c->state = stack[*top];
}

void glPushAttrib(GLbitfield mask) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 72, (int)mask, 0, 0, NULL, 0); return; }
    ffp_push_state(c, false);
}
void glPopAttrib(void) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 73, 0, 0, 0, NULL, 0); return; }
    ffp_pop_state(c, false);
    FFP_DIRTY(c, FFP_U_ALL);
}
void glPushClientAttrib(GLbitfield mask) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 74, (int)mask, 0, 0, NULL, 0); return; }
    ffp_push_state(c, true);
}
void glPopClientAttrib(void) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 75, 0, 0, 0, NULL, 0); return; }
    ffp_pop_state(c, true);
    FFP_DIRTY(c, FFP_U_ALL);
}
