#include "ffp_internal.h"

float ffp_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

void mat4_identity(float* m) {
    int i;
    for (i = 0; i < 16; i++) m[i] = 0.0f;
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

void mat4_copy(float* dst, const float* src) {
    memcpy(dst, src, sizeof(float) * 16);
}

static void mat4_mul(float* out, const float* a, const float* b) {
    /* out = a * b (column major) */
    float t[16];
    int c, r;
    for (c = 0; c < 4; c++) {
        for (r = 0; r < 4; r++) {
            t[c * 4 + r] =
                a[0 * 4 + r] * b[c * 4 + 0] +
                a[1 * 4 + r] * b[c * 4 + 1] +
                a[2 * 4 + r] * b[c * 4 + 2] +
                a[3 * 4 + r] * b[c * 4 + 3];
        }
    }
    mat4_copy(out, t);
}

void mat4_transpose(float* out, const float* a) {
    float t[16];
    int c, r;
    for (c = 0; c < 4; c++)
        for (r = 0; r < 4; r++)
            t[r * 4 + c] = a[c * 4 + r];
    mat4_copy(out, t);
}

/* Compute the normal matrix = transpose(inverse(upper-left 3x3 of m)). */
void mat3_normal_matrix(const float* m, float* out) {
    /* Build a row-major 3x3 so the classic inverse formula applies directly,
     * then store the inverse as column-major which yields inverse-transpose. */
    float a = m[0], b = m[4], c = m[8];
    float d = m[1], e = m[5], f = m[9];
    float g = m[2], h = m[6], i = m[10];
    float A = e * i - f * h;
    float B = -(d * i - f * g);
    float C = d * h - e * g;
    float det = a * A + b * B + c * C;
    float inv[9];
    if (fabsf(det) < 1e-12f) {
        memset(out, 0, sizeof(float) * 9);
        out[0] = out[4] = out[8] = 1.0f;
        return;
    }
    det = 1.0f / det;
    /* inverse in row-major order (index = row*3 + col) */
    inv[0] = A * det;
    inv[1] = -(b * i - c * h) * det;
    inv[2] = (b * f - c * e) * det;
    inv[3] = B * det;
    inv[4] = (a * i - c * g) * det;
    inv[5] = -(a * f - c * d) * det;
    inv[6] = C * det;
    inv[7] = -(a * h - b * g) * det;
    inv[8] = (a * e - b * d) * det;
    /* Row-major transpose(inverse) is column-major inverse. */
    memcpy(out, inv, sizeof(inv));
}

/* Invert a column-major 4x4 matrix. Returns false if singular. */
static bool mat4_invert(float* out, const float* m) {
    float inv[16];
    float det;
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] +
             m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] -
             m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] +
             m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] -
              m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] -
             m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] +
             m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] -
             m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] +
              m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] +
             m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] -
             m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] +
              m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] -
              m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] -
             m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] +
             m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] -
              m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] +
              m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (fabsf(det) < 1e-12f) return false;
    det = 1.0f / det;
    for (int i = 0; i < 16; i++) out[i] = inv[i] * det;
    return true;
}

/* Transform an object-space plane equation into eye coordinates:
 * p_eye = inverse(modelview)^T * p_obj. */
void mat4_transform_plane_eye(const float* m, const float* p, float* out) {
    float inv[16];
    if (!mat4_invert(inv, m)) {
        memcpy(out, p, sizeof(float) * 4);
        return;
    }
    for (int i = 0; i < 4; i++) {
        out[i] = inv[i * 4 + 0] * p[0] + inv[i * 4 + 1] * p[1] +
                 inv[i * 4 + 2] * p[2] + inv[i * 4 + 3] * p[3];
    }
}

void mat4_ortho(float* m, double l, double r, double b, double t, double n, double f) {
    float rl = (float)(r - l), tb = (float)(t - b), fn = (float)(f - n);
    mat4_identity(m);
    m[0] = 2.0f / rl;
    m[5] = 2.0f / tb;
    m[10] = -2.0f / fn;
    m[12] = -(float)(r + l) / rl;
    m[13] = -(float)(t + b) / tb;
    m[14] = -(float)(f + n) / fn;
    m[15] = 1.0f;
}

void mat4_frustum(float* m, double l, double r, double b, double t, double n, double f) {
    float rl = (float)(r - l), tb = (float)(t - b), fn = (float)(f - n);
    memset(m, 0, sizeof(float) * 16);
    m[0] = 2.0f * (float)n / rl;
    m[5] = 2.0f * (float)n / tb;
    m[8] = (float)(r + l) / rl;
    m[9] = (float)(t + b) / tb;
    m[10] = -(float)(f + n) / fn;
    m[11] = -1.0f;
    m[14] = -2.0f * (float)f * (float)n / fn;
}

/* Multiply m by a translation/scale/rotation matrix (m = m * T). */
void mat4_apply(float* m, const float* n) {
    float t[16];
    mat4_mul(t, m, n);
    mat4_copy(m, t);
}

void ffp_state_default(ffp_state_t* s) {
    int i, u;
    memset(s, 0, sizeof(*s));
    s->matrix_mode = GL_MODELVIEW;
    mat4_identity(s->modelview);
    mat4_identity(s->projection);
    for (u = 0; u < FFP_MAX_TEX; u++) mat4_identity(s->texture[u]);
    s->current_color[0] = s->current_color[1] = s->current_color[2] = s->current_color[3] = 1.0f;
    s->current_normal[2] = 1.0f;
    s->current_secondary[3] = 1.0f;
    for (u = 0; u < FFP_MAX_TEX; u++) s->current_texcoord[u][3] = 1.0f;
    s->material_front.ambient[3] = 1.0f;
    s->material_front.diffuse[3] = 1.0f;
    s->material_front.specular[3] = 1.0f;
    s->material_front.emission[3] = 1.0f;
    s->material_front.shininess = 0.0f;
    s->material_back = s->material_front;
    s->material_front.ambient[0] = s->material_front.ambient[1] = s->material_front.ambient[2] = 0.2f;
    s->material_back.ambient[0] = s->material_back.ambient[1] = s->material_back.ambient[2] = 0.2f;
    s->material_front.diffuse[0] = s->material_front.diffuse[1] = s->material_front.diffuse[2] = 0.8f;
    s->material_back.diffuse[0] = s->material_back.diffuse[1] = s->material_back.diffuse[2] = 0.8f;
    s->material_front.specular[0] = s->material_front.specular[1] = s->material_front.specular[2] = 0.0f;
    s->material_back.specular[0] = s->material_back.specular[1] = s->material_back.specular[2] = 0.0f;
    s->light.model_ambient[0] = s->light.model_ambient[1] = s->light.model_ambient[2] = 0.2f;
    s->light.model_ambient[3] = 1.0f;
    for (i = 0; i < FFP_MAX_LIGHTS; i++) {
        s->light.position[i][0] = 0.0f;
        s->light.position[i][1] = 0.0f;
        s->light.position[i][2] = 1.0f;
        s->light.position[i][3] = 0.0f;
        s->light.diffuse[i][0] = s->light.diffuse[i][1] = s->light.diffuse[i][2] = s->light.diffuse[i][3] = (i == 0) ? 1.0f : 0.0f;
        s->light.specular[i][0] = s->light.specular[i][1] = s->light.specular[i][2] = s->light.specular[i][3] = (i == 0) ? 1.0f : 0.0f;
        s->light.ambient[i][3] = 1.0f;
        s->light.spot_dir[i][0] = 0.0f;
        s->light.spot_dir[i][1] = 0.0f;
        s->light.spot_dir[i][2] = -1.0f;
        s->light.spot_cos[i] = -1.0f;
        s->light.spot_exp[i] = 0.0f;
        s->light.atten[i][0] = 1.0f;
        s->light.atten[i][1] = 0.0f;
        s->light.atten[i][2] = 0.0f;
    }
    s->fog_mode = GL_LINEAR;
    s->fog_color[0] = s->fog_color[1] = s->fog_color[2] = 0.0f;
    s->fog_color[3] = 1.0f;
    s->fog_start = 0.0f;
    s->fog_end = 1.0f;
    s->fog_density = 1.0f;
    s->fog_coord_src = GL_FRAGMENT_DEPTH;
    s->alpha_func = GL_ALWAYS;
    s->alpha_ref = 0.0f;
    s->shade_model = GL_SMOOTH;
    s->active_texture = GL_TEXTURE0;
    s->client_active_texture = GL_TEXTURE0;
    s->color_material_face = GL_FRONT_AND_BACK;
    s->color_material_mode = GL_AMBIENT_AND_DIFFUSE;
    for (u = 0; u < FFP_MAX_TEX; u++) {
        int comp;
        s->tex.env_mode[u] = GL_MODULATE;
        s->tex.env_color[u][0] = s->tex.env_color[u][1] = s->tex.env_color[u][2] = s->tex.env_color[u][3] = 0.0f;
        s->tex.target[u] = 0;
        for (comp = 0; comp < 4; comp++) {
            /* GL initial state: eye linear generation mode, disabled. */
            s->tex.gen_mode[comp][u] = 2;
            s->tex.gen_enabled[comp][u] = 0;
        }
        s->tex.gen_object[0][u][0] = 1.0f;
        s->tex.gen_object[1][u][1] = 1.0f;
        s->tex.gen_eye[0][u][0] = 1.0f;
        s->tex.gen_eye[1][u][1] = 1.0f;
    }
}
