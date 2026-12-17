#include "ffp_internal.h"

/* ------------------------------------------------------------------------- */
/* Lighting / material                                                       */
/* ------------------------------------------------------------------------- */

static void ffp_transform_light_pos(ffp_context_t* c, const float* in, float* out) {
    const float* m = c->state.modelview;
    out[0] = m[0] * in[0] + m[4] * in[1] + m[8] * in[2] + m[12] * in[3];
    out[1] = m[1] * in[0] + m[5] * in[1] + m[9] * in[2] + m[13] * in[3];
    out[2] = m[2] * in[0] + m[6] * in[1] + m[10] * in[2] + m[14] * in[3];
    out[3] = m[3] * in[0] + m[7] * in[1] + m[11] * in[2] + m[15] * in[3];
}

static void ffp_transform_dir(ffp_context_t* c, const float* in, float* out) {
    const float* m = c->state.modelview;
    out[0] = m[0] * in[0] + m[4] * in[1] + m[8] * in[2];
    out[1] = m[1] * in[0] + m[5] * in[1] + m[9] * in[2];
    out[2] = m[2] * in[0] + m[6] * in[1] + m[10] * in[2];
}

static int ffp_light_param_count(GLenum pname) {
    switch (pname) {
        case GL_POSITION:
        case GL_AMBIENT:
        case GL_DIFFUSE:
        case GL_SPECULAR:
            return 4;
        case GL_SPOT_DIRECTION:
            return 3;
        default:
            return 1;
    }
}

void ffp_light_common(GLenum light, GLenum pname, const float* params) {
    ffp_context_t* c = FFP;
    int i;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_LIGHTING);
    i = (int)light - GL_LIGHT0;
    if (i < 0 || i >= FFP_MAX_LIGHTS) return;
    if (c->recording) { ffp_record(c, 60, (int)light, (int)pname, 0, params, ffp_light_param_count(pname)); return; }
    switch (pname) {
        case GL_AMBIENT: memcpy(c->state.light.ambient[i], params, sizeof(float) * 4); break;
        case GL_DIFFUSE: memcpy(c->state.light.diffuse[i], params, sizeof(float) * 4); break;
        case GL_SPECULAR: memcpy(c->state.light.specular[i], params, sizeof(float) * 4); break;
        case GL_POSITION: {
            float tmp[4];
            ffp_transform_light_pos(c, params, tmp);
            memcpy(c->state.light.position[i], tmp, sizeof(float) * 4);
            break;
        }
        case GL_SPOT_DIRECTION: {
            float tmp[3];
            ffp_transform_dir(c, params, tmp);
            memcpy(c->state.light.spot_dir[i], tmp, sizeof(float) * 3);
            break;
        }
        case GL_SPOT_EXPONENT: c->state.light.spot_exp[i] = params[0]; break;
        case GL_SPOT_CUTOFF:
            c->state.light.spot_cos[i] = cosf(params[0] * (FFP_PI / 180.0f));
            c->state.light.spotlight[i] = (params[0] < 90.0f && params[0] >= 0.0f) ? 1 : 0;
            break;
        case GL_CONSTANT_ATTENUATION: c->state.light.atten[i][0] = params[0]; break;
        case GL_LINEAR_ATTENUATION: c->state.light.atten[i][1] = params[0]; break;
        case GL_QUADRATIC_ATTENUATION: c->state.light.atten[i][2] = params[0]; break;
        default: break;
    }
}

void glLightf(GLenum light, GLenum pname, GLfloat param) {
    float p[4] = { param, 0, 0, 1 };
    if (pname == GL_SPOT_DIRECTION) { p[0] = param; p[1] = 0; p[2] = 0; }
    ffp_light_common(light, pname, p);
}
void glLighti(GLenum light, GLenum pname, GLint param) { float p[4] = { (float)param, 0, 0, 1 }; ffp_light_common(light, pname, p); }
void glLightfv(GLenum light, GLenum pname, const GLfloat* params) { ffp_light_common(light, pname, params); }
void glLightiv(GLenum light, GLenum pname, const GLint* params) {
    float p[4] = { 0, 0, 0, 0 };
    int n = ffp_light_param_count(pname);
    for (int i = 0; i < n; i++) p[i] = (float)params[i];
    ffp_light_common(light, pname, p);
}

static int ffp_light_model_param_count(GLenum pname) {
    return (pname == GL_LIGHT_MODEL_AMBIENT) ? 4 : 1;
}

void ffp_light_model_common(GLenum pname, const float* params) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_LIGHTING);
    if (c->recording) { ffp_record(c, 61, (int)pname, 0, 0, params, ffp_light_model_param_count(pname)); return; }
    switch (pname) {
        case GL_LIGHT_MODEL_AMBIENT: memcpy(c->state.light.model_ambient, params, sizeof(float) * 4); break;
        case GL_LIGHT_MODEL_LOCAL_VIEWER: c->state.light.local_viewer = params[0] != 0.0f; break;
        case GL_LIGHT_MODEL_TWO_SIDE: c->state.light.two_side = params[0] != 0.0f; break;
        case GL_LIGHT_MODEL_COLOR_CONTROL: c->state.color_sum = (params[0] == GL_SEPARATE_SPECULAR_COLOR); break;
        default: break;
    }
}
void glLightModelf(GLenum pname, GLfloat param) { float p[4] = { param, 0, 0, 0 }; ffp_light_model_common(pname, p); }
void glLightModeli(GLenum pname, GLint param) { float p[4] = { (float)param, 0, 0, 0 }; ffp_light_model_common(pname, p); }
void glLightModelfv(GLenum pname, const GLfloat* params) { ffp_light_model_common(pname, params); }
void glLightModeliv(GLenum pname, const GLint* params) {
    float p[4] = { 0, 0, 0, 0 };
    int n = ffp_light_model_param_count(pname);
    for (int i = 0; i < n; i++) p[i] = (float)params[i];
    ffp_light_model_common(pname, p);
}

static int ffp_material_param_count(GLenum pname) {
    return (pname == GL_SHININESS) ? 1 : 4;
}

void ffp_material_common(GLenum face, GLenum pname, const float* params) {
    ffp_context_t* c = FFP;
    ffp_material_t* mf;
    ffp_material_t* mb;
    if (!c) return;
    mf = &c->state.material_front;
    mb = &c->state.material_back;
    FFP_DIRTY(c, FFP_U_LIGHTING);
    if (c->recording) { ffp_record(c, 62, (int)face, (int)pname, 0, params, ffp_material_param_count(pname)); return; }
    {
        int fronts = (face == GL_FRONT || face == GL_FRONT_AND_BACK);
        int backs = (face == GL_BACK || face == GL_FRONT_AND_BACK);
        switch (pname) {
            case GL_AMBIENT:
                if (fronts) memcpy(mf->ambient, params, sizeof(float) * 4);
                if (backs) memcpy(mb->ambient, params, sizeof(float) * 4);
                break;
            case GL_DIFFUSE:
                if (fronts) memcpy(mf->diffuse, params, sizeof(float) * 4);
                if (backs) memcpy(mb->diffuse, params, sizeof(float) * 4);
                break;
            case GL_SPECULAR:
                if (fronts) memcpy(mf->specular, params, sizeof(float) * 4);
                if (backs) memcpy(mb->specular, params, sizeof(float) * 4);
                break;
            case GL_EMISSION:
                if (fronts) memcpy(mf->emission, params, sizeof(float) * 4);
                if (backs) memcpy(mb->emission, params, sizeof(float) * 4);
                break;
            case GL_SHININESS:
                if (fronts) mf->shininess = params[0];
                if (backs) mb->shininess = params[0];
                break;
            case GL_AMBIENT_AND_DIFFUSE:
                if (fronts) { memcpy(mf->ambient, params, sizeof(float) * 4); memcpy(mf->diffuse, params, sizeof(float) * 4); }
                if (backs) { memcpy(mb->ambient, params, sizeof(float) * 4); memcpy(mb->diffuse, params, sizeof(float) * 4); }
                break;
            default: break;
        }
    }
}
void glMaterialf(GLenum face, GLenum pname, GLfloat param) { float p[4] = { param, 0, 0, 1 }; ffp_material_common(face, pname, p); }
void glMateriali(GLenum face, GLenum pname, GLint param) { float p[4] = { (float)param, 0, 0, 1 }; ffp_material_common(face, pname, p); }
void glMaterialfv(GLenum face, GLenum pname, const GLfloat* params) { ffp_material_common(face, pname, params); }
void glMaterialiv(GLenum face, GLenum pname, const GLint* params) {
    float p[4] = { 0, 0, 0, 0 };
    int n = ffp_material_param_count(pname);
    for (int i = 0; i < n; i++) p[i] = (float)params[i];
    ffp_material_common(face, pname, p);
}

void glColorMaterial(GLenum face, GLenum mode) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_LIGHTING);
    if (c->recording) { ffp_record(c, 63, (int)face, (int)mode, 0, NULL, 0); return; }
    c->state.color_material_face = face;
    c->state.color_material_mode = mode;
}

void glShadeModel(GLenum mode) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_LIGHTING);
    if (c->recording) { ffp_record(c, 64, (int)mode, 0, 0, NULL, 0); return; }
    c->state.shade_model = mode;
}

/* ------------------------------------------------------------------------- */
/* Fog / alpha test                                                          */
/* ------------------------------------------------------------------------- */

static int ffp_fog_param_count(GLenum pname) {
    return (pname == GL_FOG_COLOR) ? 4 : 1;
}

void ffp_fog_common(GLenum pname, const float* params) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_FOG);
    if (c->recording) { ffp_record(c, 68, (int)pname, 0, 0, params, ffp_fog_param_count(pname)); return; }
    switch (pname) {
        case GL_FOG_MODE: c->state.fog_mode = (int)params[0]; break;
        case GL_FOG_COLOR: memcpy(c->state.fog_color, params, sizeof(float) * 4); break;
        case GL_FOG_DENSITY: c->state.fog_density = params[0]; break;
        case GL_FOG_START: c->state.fog_start = params[0]; break;
        case GL_FOG_END: c->state.fog_end = params[0]; break;
        case GL_FOG_INDEX: break;
        case GL_FOG_COORD_SRC: c->state.fog_coord_src = (int)params[0]; break;
        default: break;
    }
}
void glFogf(GLenum pname, GLfloat param) { float p[4] = { param, 0, 0, 1 }; ffp_fog_common(pname, p); }
void glFogi(GLenum pname, GLint param) { float p[4] = { (float)param, 0, 0, 1 }; ffp_fog_common(pname, p); }
void glFogfv(GLenum pname, const GLfloat* params) { ffp_fog_common(pname, params); }
void glFogiv(GLenum pname, const GLint* params) {
    float p[4] = { 0, 0, 0, 0 };
    int n = ffp_fog_param_count(pname);
    for (int i = 0; i < n; i++) p[i] = (float)params[i];
    ffp_fog_common(pname, p);
}

void glAlphaFunc(GLenum func, GLclampf ref) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_ALPHA);
    if (c->recording) { float f[1] = { (float)ref }; ffp_record(c, 67, (int)func, 0, 0, f, 1); return; }
    c->state.alpha_func = func;
    c->state.alpha_ref = ref;
}

/* ------------------------------------------------------------------------- */
/* Texture environment / coordinate generation                               */
/* ------------------------------------------------------------------------- */

static int ffp_active_unit(ffp_context_t* c) {
    int u = c->state.active_texture - GL_TEXTURE0;
    if (u < 0 || u >= FFP_MAX_TEX) u = 0;
    return u;
}

static int ffp_texenv_param_count(GLenum pname) {
    return (pname == GL_TEXTURE_ENV_COLOR) ? 4 : 1;
}

void ffp_texenv_common(GLenum target, GLenum pname, const float* params) {
    ffp_context_t* c = FFP;
    int u;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_TEXENV);
    if (c->recording) { ffp_record(c, 65, (int)target, (int)pname, 0, params, ffp_texenv_param_count(pname)); return; }
    u = ffp_active_unit(c);
    switch (pname) {
        case GL_TEXTURE_ENV_MODE: c->state.tex.env_mode[u] = (int)params[0]; break;
        case GL_TEXTURE_ENV_COLOR: memcpy(c->state.tex.env_color[u], params, sizeof(float) * 4); break;
        default: break;
    }
}
void glTexEnvf(GLenum target, GLenum pname, GLfloat param) { float p[4] = { param, 0, 0, 0 }; ffp_texenv_common(target, pname, p); }
void glTexEnvi(GLenum target, GLenum pname, GLint param) { float p[4] = { (float)param, 0, 0, 0 }; ffp_texenv_common(target, pname, p); }
void glTexEnvfv(GLenum target, GLenum pname, const GLfloat* params) { ffp_texenv_common(target, pname, params); }
void glTexEnviv(GLenum target, GLenum pname, const GLint* params) {
    float p[4] = { 0, 0, 0, 0 };
    int n = ffp_texenv_param_count(pname);
    for (int i = 0; i < n; i++) p[i] = (float)params[i];
    ffp_texenv_common(target, pname, p);
}

static int ffp_texgen_mode_from_enum(GLenum mode) {
    switch (mode) {
        case GL_OBJECT_LINEAR: return 1;
        case GL_EYE_LINEAR: return 2;
        case GL_SPHERE_MAP: return 3;
        case GL_REFLECTION_MAP: return 4;
        case GL_NORMAL_MAP: return 5;
        default: return 0;
    }
}

static int ffp_texgen_param_count(GLenum pname) {
    return (pname == GL_OBJECT_PLANE || pname == GL_EYE_PLANE) ? 4 : 1;
}

void ffp_texgen_common(GLenum coord, GLenum pname, const float* params) {
    ffp_context_t* c = FFP;
    int u, comp;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_TEXENV);
    if (c->recording) { ffp_record(c, 66, (int)coord, (int)pname, 0, params, ffp_texgen_param_count(pname)); return; }
    u = ffp_active_unit(c);
    if (coord == GL_S) comp = 0;
    else if (coord == GL_T) comp = 1;
    else if (coord == GL_R) comp = 2;
    else if (coord == GL_Q) comp = 3;
    else return;
    if (pname == GL_TEXTURE_GEN_MODE) {
        c->state.tex.gen_mode[comp][u] = ffp_texgen_mode_from_enum((GLenum)params[0]);
    } else if (pname == GL_OBJECT_PLANE) {
        memcpy(c->state.tex.gen_object[comp][u], params, sizeof(float) * 4);
    } else if (pname == GL_EYE_PLANE) {
        float tmp[4];
        mat4_transform_plane_eye(c->state.modelview, params, tmp);
        memcpy(c->state.tex.gen_eye[comp][u], tmp, sizeof(float) * 4);
    }
}
void glTexGenf(GLenum coord, GLenum pname, GLfloat param) { float p[4] = { param, 0, 0, 0 }; ffp_texgen_common(coord, pname, p); }
void glTexGeni(GLenum coord, GLenum pname, GLint param) { float p[4] = { (float)param, 0, 0, 0 }; ffp_texgen_common(coord, pname, p); }
void glTexGenfv(GLenum coord, GLenum pname, const GLfloat* params) { ffp_texgen_common(coord, pname, params); }
void glTexGeniv(GLenum coord, GLenum pname, const GLint* params) {
    float p[4] = { 0, 0, 0, 0 };
    int n = ffp_texgen_param_count(pname);
    for (int i = 0; i < n; i++) p[i] = (float)params[i];
    ffp_texgen_common(coord, pname, p);
}
void glTexGend(GLenum coord, GLenum pname, GLdouble param) { glTexGenf(coord, pname, (float)param); }
void glTexGendv(GLenum coord, GLenum pname, const GLdouble* params) {
    float p[4] = { 0, 0, 0, 0 };
    int n = ffp_texgen_param_count(pname);
    for (int i = 0; i < n; i++) p[i] = (float)params[i];
    ffp_texgen_common(coord, pname, p);
}

void glGetTexEnviv(GLenum target, GLenum pname, GLint* params) {
    ffp_context_t* c = FFP;
    int u;
    if (!c) return;
    u = ffp_active_unit(c);
    if (pname == GL_TEXTURE_ENV_MODE) params[0] = c->state.tex.env_mode[u];
    else if (pname == GL_TEXTURE_ENV_COLOR) { params[0] = (GLint)c->state.tex.env_color[u][0]; params[1] = (GLint)c->state.tex.env_color[u][1]; params[2] = (GLint)c->state.tex.env_color[u][2]; params[3] = (GLint)c->state.tex.env_color[u][3]; }
}
void glGetTexEnvfv(GLenum target, GLenum pname, GLfloat* params) {
    ffp_context_t* c = FFP;
    int u;
    if (!c) return;
    u = ffp_active_unit(c);
    if (pname == GL_TEXTURE_ENV_MODE) params[0] = (float)c->state.tex.env_mode[u];
    else if (pname == GL_TEXTURE_ENV_COLOR) memcpy(params, c->state.tex.env_color[u], sizeof(float) * 4);
}

/* ------------------------------------------------------------------------- */
/* Clip planes                                                               */
/* ------------------------------------------------------------------------- */

void glClipPlane(GLenum plane, const GLdouble* equation) {
    ffp_context_t* c = FFP;
    int p;
    float obj[4], eye[4];
    const float* m;
    if (!c) return;
    FFP_DIRTY(c, FFP_U_CLIP);
    p = (int)plane - GL_CLIP_PLANE0;
    if (p < 0 || p >= FFP_MAX_CLIP) return;
    if (c->recording) {
        float f[4] = { (float)equation[0], (float)equation[1], (float)equation[2], (float)equation[3] };
        ffp_record(c, 69, (int)plane, 0, 0, f, 4);
        return;
    }
    obj[0] = (float)equation[0]; obj[1] = (float)equation[1];
    obj[2] = (float)equation[2]; obj[3] = (float)equation[3];
    memcpy(c->state.clip_plane_object[p], obj, sizeof(float) * 4);
    m = c->state.modelview;
    mat4_transform_plane_eye(m, obj, eye);
    memcpy(c->state.clip_plane[p], eye, sizeof(float) * 4);
}

void glGetClipPlane(GLenum plane, GLdouble* equation) {
    ffp_context_t* c = FFP;
    int p;
    if (!c) return;
    p = (int)plane - GL_CLIP_PLANE0;
    if (p < 0 || p >= FFP_MAX_CLIP) return;
    for (int i = 0; i < 4; i++) equation[i] = (GLdouble)c->state.clip_plane[p][i];
}

/* ------------------------------------------------------------------------- */
/* Light / material / texgen queries                                         */
/* ------------------------------------------------------------------------- */

void glGetLightfv(GLenum light, GLenum pname, GLfloat* params) {
    ffp_context_t* c = FFP;
    int i;
    if (!c || !params) return;
    i = (int)light - GL_LIGHT0;
    if (i < 0 || i >= FFP_MAX_LIGHTS) return;
    switch (pname) {
        case GL_AMBIENT: memcpy(params, c->state.light.ambient[i], sizeof(float) * 4); break;
        case GL_DIFFUSE: memcpy(params, c->state.light.diffuse[i], sizeof(float) * 4); break;
        case GL_SPECULAR: memcpy(params, c->state.light.specular[i], sizeof(float) * 4); break;
        case GL_POSITION: memcpy(params, c->state.light.position[i], sizeof(float) * 4); break;
        case GL_SPOT_DIRECTION: memcpy(params, c->state.light.spot_dir[i], sizeof(float) * 3); break;
        case GL_SPOT_EXPONENT: params[0] = c->state.light.spot_exp[i]; break;
        case GL_SPOT_CUTOFF: {
            float cs = ffp_clampf(c->state.light.spot_cos[i], -1.0f, 1.0f);
            params[0] = acosf(cs) * (180.0f / FFP_PI);
            break;
        }
        case GL_CONSTANT_ATTENUATION: params[0] = c->state.light.atten[i][0]; break;
        case GL_LINEAR_ATTENUATION: params[0] = c->state.light.atten[i][1]; break;
        case GL_QUADRATIC_ATTENUATION: params[0] = c->state.light.atten[i][2]; break;
        default: break;
    }
}

void glGetLightiv(GLenum light, GLenum pname, GLint* params) {
    GLfloat tmp[4] = { 0, 0, 0, 0 };
    int n = ffp_light_param_count(pname);
    glGetLightfv(light, pname, tmp);
    if (pname == GL_SPOT_CUTOFF || pname == GL_SPOT_EXPONENT ||
        pname == GL_CONSTANT_ATTENUATION || pname == GL_LINEAR_ATTENUATION ||
        pname == GL_QUADRATIC_ATTENUATION)
        n = 1;
    for (int i = 0; i < n; i++) params[i] = (GLint)tmp[i];
}

void glGetMaterialfv(GLenum face, GLenum pname, GLfloat* params) {
    ffp_context_t* c = FFP;
    const ffp_material_t* m;
    if (!c || !params) return;
    if (face == GL_BACK) m = &c->state.material_back;
    else if (face == GL_FRONT || face == GL_FRONT_AND_BACK) m = &c->state.material_front;
    else return;
    switch (pname) {
        case GL_AMBIENT: memcpy(params, m->ambient, sizeof(float) * 4); break;
        case GL_DIFFUSE: memcpy(params, m->diffuse, sizeof(float) * 4); break;
        case GL_SPECULAR: memcpy(params, m->specular, sizeof(float) * 4); break;
        case GL_EMISSION: memcpy(params, m->emission, sizeof(float) * 4); break;
        case GL_SHININESS: params[0] = m->shininess; break;
        default: break;
    }
}

void glGetMaterialiv(GLenum face, GLenum pname, GLint* params) {
    GLfloat tmp[4] = { 0, 0, 0, 0 };
    int n = (pname == GL_SHININESS) ? 1 : 4;
    glGetMaterialfv(face, pname, tmp);
    for (int i = 0; i < n; i++) params[i] = (GLint)tmp[i];
}

static GLenum ffp_texgen_mode_to_enum(int mode) {
    switch (mode) {
        case 1: return GL_OBJECT_LINEAR;
        case 2: return GL_EYE_LINEAR;
        case 3: return GL_SPHERE_MAP;
        case 4: return GL_REFLECTION_MAP;
        case 5: return GL_NORMAL_MAP;
        default: return GL_EYE_LINEAR;
    }
}

static int ffp_texgen_comp(GLenum coord) {
    if (coord == GL_S) return 0;
    if (coord == GL_T) return 1;
    if (coord == GL_R) return 2;
    if (coord == GL_Q) return 3;
    return -1;
}

void glGetTexGenfv(GLenum coord, GLenum pname, GLfloat* params) {
    ffp_context_t* c = FFP;
    int comp, u;
    if (!c || !params) return;
    comp = ffp_texgen_comp(coord);
    if (comp < 0) return;
    u = ffp_active_unit(c);
    if (pname == GL_TEXTURE_GEN_MODE) params[0] = (GLfloat)ffp_texgen_mode_to_enum(c->state.tex.gen_mode[comp][u]);
    else if (pname == GL_OBJECT_PLANE) memcpy(params, c->state.tex.gen_object[comp][u], sizeof(float) * 4);
    else if (pname == GL_EYE_PLANE) memcpy(params, c->state.tex.gen_eye[comp][u], sizeof(float) * 4);
}

void glGetTexGeniv(GLenum coord, GLenum pname, GLint* params) {
    ffp_context_t* c = FFP;
    int comp, u;
    if (!c || !params) return;
    comp = ffp_texgen_comp(coord);
    if (comp < 0) return;
    u = ffp_active_unit(c);
    if (pname == GL_TEXTURE_GEN_MODE) params[0] = (GLint)ffp_texgen_mode_to_enum(c->state.tex.gen_mode[comp][u]);
    else if (pname == GL_OBJECT_PLANE) {
        for (int i = 0; i < 4; i++) params[i] = (GLint)c->state.tex.gen_object[comp][u][i];
    } else if (pname == GL_EYE_PLANE) {
        for (int i = 0; i < 4; i++) params[i] = (GLint)c->state.tex.gen_eye[comp][u][i];
    }
}

void glGetTexGendv(GLenum coord, GLenum pname, GLdouble* params) {
    GLfloat tmp[4] = { 0, 0, 0, 0 };
    glGetTexGenfv(coord, pname, tmp);
    int n = (pname == GL_OBJECT_PLANE || pname == GL_EYE_PLANE) ? 4 : 1;
    for (int i = 0; i < n; i++) params[i] = (GLdouble)tmp[i];
}
