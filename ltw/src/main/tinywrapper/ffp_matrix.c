#include "ffp_internal.h"

static float* ffp_current_matrix(ffp_context_t* c) {
    ffp_state_t* s = &c->state;
    if (s->matrix_mode == GL_PROJECTION) {
        FFP_DIRTY(c, FFP_U_PROJ);
        return s->projection;
    }
    if (s->matrix_mode == GL_TEXTURE) {
        int u = s->active_texture - GL_TEXTURE0;
        if (u < 0 || u >= FFP_MAX_TEX) u = 0;
        FFP_DIRTY(c, FFP_U_TEXMAT);
        return s->texture[u];
    }
    FFP_DIRTY(c, FFP_U_MV);
    return s->modelview;
}


void glMatrixMode(GLenum mode) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record(c, 10, (int)mode, 0, 0, NULL, 0); return; }
    c->state.matrix_mode = mode;
}

void glLoadIdentity(void) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 11, 0, 0, 0, NULL, 0); return; }
    mat4_identity(ffp_current_matrix(c));
}

void glLoadMatrixf(const GLfloat* m) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 12, 0, 0, 0, m, 16); return; }
    mat4_copy(ffp_current_matrix(c), m);
}

void glLoadMatrixd(const GLdouble* m) {
    float f[16];
    int i;
    for (i = 0; i < 16; i++) f[i] = (float)m[i];
    glLoadMatrixf(f);
}

void glMultMatrixf(const GLfloat* m) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 13, 0, 0, 0, m, 16); return; }
    mat4_apply(ffp_current_matrix(c), m);
}

void glMultMatrixd(const GLdouble* m) {
    float f[16];
    int i;
    for (i = 0; i < 16; i++) f[i] = (float)m[i];
    glMultMatrixf(f);
}

void glLoadTransposeMatrixf(const GLfloat* m) {
    float t[16];
    mat4_transpose(t, m);
    glLoadMatrixf(t);
}

void glLoadTransposeMatrixd(const GLdouble* m) {
    float f[16], t[16];
    int i;
    for (i = 0; i < 16; i++) f[i] = (float)m[i];
    mat4_transpose(t, f);
    glLoadMatrixf(t);
}

void glMultTransposeMatrixf(const GLfloat* m) {
    float t[16];
    mat4_transpose(t, m);
    glMultMatrixf(t);
}

void glMultTransposeMatrixd(const GLdouble* m) {
    float f[16], t[16];
    int i;
    for (i = 0; i < 16; i++) f[i] = (float)m[i];
    mat4_transpose(t, f);
    glMultMatrixf(t);
}

void glPushMatrix(void) {
    ffp_context_t* c = FFP;
    ffp_state_t* s;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record(c, 14, 0, 0, 0, NULL, 0); return; }
    s = &c->state;
    if (s->matrix_mode == GL_PROJECTION) {
        if (s->projection_top + 1 < FFP_MAX_MATRIX_STACK) {
            mat4_copy(s->projection_stack[s->projection_top], s->projection);
            s->projection_top++;
        }
    } else if (s->matrix_mode == GL_TEXTURE) {
        int u = s->active_texture - GL_TEXTURE0;
        if (u < 0 || u >= FFP_MAX_TEX) u = 0;
        if (s->texture_top[u] + 1 < FFP_MAX_MATRIX_STACK) {
            mat4_copy(s->texture_stack[u][s->texture_top[u]], s->texture[u]);
            s->texture_top[u]++;
        }
    } else {
        if (s->modelview_top + 1 < FFP_MAX_MATRIX_STACK) {
            mat4_copy(s->modelview_stack[s->modelview_top], s->modelview);
            s->modelview_top++;
        }
    }
}

void glPopMatrix(void) {
    ffp_context_t* c = FFP;
    ffp_state_t* s;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record(c, 15, 0, 0, 0, NULL, 0); return; }
    s = &c->state;
    if (s->matrix_mode == GL_PROJECTION) {
        FFP_DIRTY(c, FFP_U_PROJ);
        if (s->projection_top > 0) { s->projection_top--; mat4_copy(s->projection, s->projection_stack[s->projection_top]); }
    } else if (s->matrix_mode == GL_TEXTURE) {
        int u = s->active_texture - GL_TEXTURE0;
        if (u < 0 || u >= FFP_MAX_TEX) u = 0;
        FFP_DIRTY(c, FFP_U_TEXMAT);
        if (s->texture_top[u] > 0) { s->texture_top[u]--; mat4_copy(s->texture[u], s->texture_stack[u][s->texture_top[u]]); }
    } else {
        FFP_DIRTY(c, FFP_U_MV);
        if (s->modelview_top > 0) { s->modelview_top--; mat4_copy(s->modelview, s->modelview_stack[s->modelview_top]); }
    }
}

void glOrtho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f) {
    ffp_context_t* c = FFP;
    float m[16];
    if (!c) return;
    if (c->recording) {
        float p[6] = { (float)l, (float)r, (float)b, (float)t, (float)n, (float)f };
        ffp_record(c, 16, 0, 0, 0, p, 6);
        return;
    }
    mat4_ortho(m, l, r, b, t, n, f);
    mat4_apply(ffp_current_matrix(c), m);
}

void glFrustum(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f) {
    ffp_context_t* c = FFP;
    float m[16];
    if (!c) return;
    if (c->recording) {
        float p[6] = { (float)l, (float)r, (float)b, (float)t, (float)n, (float)f };
        ffp_record(c, 17, 0, 0, 0, p, 6);
        return;
    }
    mat4_frustum(m, l, r, b, t, n, f);
    mat4_apply(ffp_current_matrix(c), m);
}

void glTranslatef(GLfloat x, GLfloat y, GLfloat z) {
    ffp_context_t* c = FFP;
    float m[16];
    if (!c) return;
    mat4_identity(m);
    m[12] = x; m[13] = y; m[14] = z;
    if (c->recording) { float f[3] = { x, y, z }; ffp_record(c, 18, 0, 0, 0, f, 3); return; }
    mat4_apply(ffp_current_matrix(c), m);
}

void glTranslated(GLdouble x, GLdouble y, GLdouble z) {
    glTranslatef((GLfloat)x, (GLfloat)y, (GLfloat)z);
}

void glScalef(GLfloat x, GLfloat y, GLfloat z) {
    ffp_context_t* c = FFP;
    float m[16];
    if (!c) return;
    mat4_identity(m);
    m[0] = x; m[5] = y; m[10] = z;
    if (c->recording) { float f[3] = { x, y, z }; ffp_record(c, 19, 0, 0, 0, f, 3); return; }
    mat4_apply(ffp_current_matrix(c), m);
}

void glScaled(GLdouble x, GLdouble y, GLdouble z) {
    glScalef((GLfloat)x, (GLfloat)y, (GLfloat)z);
}

void glRotatef(GLfloat angle, GLfloat x, GLfloat y, GLfloat z) {
    ffp_context_t* c = FFP;
    float m[16];
    float rad = angle * (FFP_PI / 180.0f);
    float co = cosf(rad), si = sinf(rad);
    float len = sqrtf(x * x + y * y + z * z);
    if (len < 1e-8f) return;
    x /= len; y /= len; z /= len;
    mat4_identity(m);
    m[0] = co + x * x * (1 - co);
    m[1] = y * x * (1 - co) + z * si;
    m[2] = z * x * (1 - co) - y * si;
    m[4] = x * y * (1 - co) - z * si;
    m[5] = co + y * y * (1 - co);
    m[6] = z * y * (1 - co) + x * si;
    m[8] = x * z * (1 - co) + y * si;
    m[9] = y * z * (1 - co) - x * si;
    m[10] = co + z * z * (1 - co);
    if (!c) return;
    if (c->recording) { float f[4] = { angle, x, y, z }; ffp_record(c, 20, 0, 0, 0, f, 4); return; }
    mat4_apply(ffp_current_matrix(c), m);
}

void glRotated(GLdouble angle, GLdouble x, GLdouble y, GLdouble z) {
    glRotatef((GLfloat)angle, (GLfloat)x, (GLfloat)y, (GLfloat)z);
}

/* ------------------------------------------------------------------------- */
/* Immediate mode entry points                                               */
/* ------------------------------------------------------------------------- */

void glBegin(GLenum mode) {
    ffp_context_t* c = ffp_ensure();
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { ffp_record(c, 30, (int)mode, 0, 0, NULL, 0); }
    c->state.in_begin_marker = 1;
    c->state.begin_mode = mode;
    c->imm_count = 0;
}

void glEnd(void) {
    ffp_context_t* c = FFP;
    if (!c) return;
    if (c->recording) { ffp_record(c, 31, 0, 0, 0, NULL, 0); }
    ffp_imm_flush(c);
    c->state.in_begin_marker = 0;
}

void ffp_set_color4(float r, float g, float b, float a) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { float f[4] = { r, g, b, a }; ffp_record(c, 50, 0, 0, 0, f, 4); return; }
    c->state.current_color[0] = r; c->state.current_color[1] = g;
    c->state.current_color[2] = b; c->state.current_color[3] = a;
}
static void ffp_set_color3(float r, float g, float b) { ffp_set_color4(r, g, b, 1.0f); }

void glColor3f(GLfloat r, GLfloat g, GLfloat b) { ffp_set_color3(r, g, b); }
void glColor3d(GLdouble r, GLdouble g, GLdouble b) { ffp_set_color3((float)r, (float)g, (float)b); }
void glColor3b(GLbyte r, GLbyte g, GLbyte b) { ffp_set_color3(r / 127.0f, g / 127.0f, b / 127.0f); }
void glColor3ub(GLubyte r, GLubyte g, GLubyte b) { ffp_set_color3(r / 255.0f, g / 255.0f, b / 255.0f); }
void glColor3s(GLshort r, GLshort g, GLshort b) { ffp_set_color3(r / 32767.0f, g / 32767.0f, b / 32767.0f); }
void glColor3us(GLushort r, GLushort g, GLushort b) { ffp_set_color3(r / 65535.0f, g / 65535.0f, b / 65535.0f); }
void glColor3i(GLint r, GLint g, GLint b) { ffp_set_color3(r / 2147483647.0f, g / 2147483647.0f, b / 2147483647.0f); }
void glColor3ui(GLuint r, GLuint g, GLuint b) { ffp_set_color3(r / 4294967295.0f, g / 4294967295.0f, b / 4294967295.0f); }
void glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a) { ffp_set_color4(r, g, b, a); }
void glColor4d(GLdouble r, GLdouble g, GLdouble b, GLdouble a) { ffp_set_color4((float)r, (float)g, (float)b, (float)a); }
void glColor4b(GLbyte r, GLbyte g, GLbyte b, GLbyte a) { ffp_set_color4(r / 127.0f, g / 127.0f, b / 127.0f, a / 127.0f); }
void glColor4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a) { ffp_set_color4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f); }
void glColor4s(GLshort r, GLshort g, GLshort b, GLshort a) { ffp_set_color4(r / 32767.0f, g / 32767.0f, b / 32767.0f, a / 32767.0f); }
void glColor4us(GLushort r, GLushort g, GLushort b, GLushort a) { ffp_set_color4(r / 65535.0f, g / 65535.0f, b / 65535.0f, a / 65535.0f); }
void glColor4i(GLint r, GLint g, GLint b, GLint a) { ffp_set_color4(r / 2147483647.0f, g / 2147483647.0f, b / 2147483647.0f, a / 2147483647.0f); }
void glColor4ui(GLuint r, GLuint g, GLuint b, GLuint a) { ffp_set_color4(r / 4294967295.0f, g / 4294967295.0f, b / 4294967295.0f, a / 4294967295.0f); }

void glColor3fv(const GLfloat* v) { ffp_set_color3(v[0], v[1], v[2]); }
void glColor3dv(const GLdouble* v) { ffp_set_color3((float)v[0], (float)v[1], (float)v[2]); }
void glColor3bv(const GLbyte* v) { glColor3b(v[0], v[1], v[2]); }
void glColor3ubv(const GLubyte* v) { glColor3ub(v[0], v[1], v[2]); }
void glColor3sv(const GLshort* v) { glColor3s(v[0], v[1], v[2]); }
void glColor3usv(const GLushort* v) { glColor3us(v[0], v[1], v[2]); }
void glColor3iv(const GLint* v) { glColor3i(v[0], v[1], v[2]); }
void glColor3uiv(const GLuint* v) { glColor3ui(v[0], v[1], v[2]); }
void glColor4fv(const GLfloat* v) { ffp_set_color4(v[0], v[1], v[2], v[3]); }
void glColor4dv(const GLdouble* v) { ffp_set_color4((float)v[0], (float)v[1], (float)v[2], (float)v[3]); }
void glColor4bv(const GLbyte* v) { glColor4b(v[0], v[1], v[2], v[3]); }
void glColor4ubv(const GLubyte* v) { glColor4ub(v[0], v[1], v[2], v[3]); }
void glColor4sv(const GLshort* v) { glColor4s(v[0], v[1], v[2], v[3]); }
void glColor4usv(const GLushort* v) { glColor4us(v[0], v[1], v[2], v[3]); }
void glColor4iv(const GLint* v) { glColor4i(v[0], v[1], v[2], v[3]); }
void glColor4uiv(const GLuint* v) { glColor4ui(v[0], v[1], v[2], v[3]); }

void ffp_set_normal3(float x, float y, float z) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { float f[3] = { x, y, z }; ffp_record(c, 51, 0, 0, 0, f, 3); return; }
    c->state.current_normal[0] = x; c->state.current_normal[1] = y; c->state.current_normal[2] = z;
}
void glNormal3f(GLfloat x, GLfloat y, GLfloat z) { ffp_set_normal3(x, y, z); }
void glNormal3d(GLdouble x, GLdouble y, GLdouble z) { ffp_set_normal3((float)x, (float)y, (float)z); }
void glNormal3b(GLbyte x, GLbyte y, GLbyte z) { ffp_set_normal3(x / 127.0f, y / 127.0f, z / 127.0f); }
void glNormal3s(GLshort x, GLshort y, GLshort z) { ffp_set_normal3(x / 32767.0f, y / 32767.0f, z / 32767.0f); }
void glNormal3i(GLint x, GLint y, GLint z) { ffp_set_normal3((float)x, (float)y, (float)z); }
void glNormal3fv(const GLfloat* v) { ffp_set_normal3(v[0], v[1], v[2]); }
void glNormal3dv(const GLdouble* v) { ffp_set_normal3((float)v[0], (float)v[1], (float)v[2]); }
void glNormal3bv(const GLbyte* v) { glNormal3b(v[0], v[1], v[2]); }
void glNormal3sv(const GLshort* v) { glNormal3s(v[0], v[1], v[2]); }
void glNormal3iv(const GLint* v) { glNormal3i(v[0], v[1], v[2]); }

void ffp_set_texcoord(int unit, float x, float y, float z, float w) {
    ffp_context_t* c = FFP;
    if (!c || unit < 0 || unit >= FFP_MAX_TEX) return;
    FFP_MARK(c);
    if (c->recording) { float f[4] = { x, y, z, w }; ffp_record(c, 52, unit, 0, 0, f, 4); return; }
    c->state.current_texcoord[unit][0] = x;
    c->state.current_texcoord[unit][1] = y;
    c->state.current_texcoord[unit][2] = z;
    c->state.current_texcoord[unit][3] = w;
}
void glTexCoord1f(GLfloat x) { ffp_context_t* c = FFP; if (c) ffp_set_texcoord(c->state.active_texture - GL_TEXTURE0, x, 0, 0, 1); }
void glTexCoord2f(GLfloat x, GLfloat y) { ffp_context_t* c = FFP; if (c) ffp_set_texcoord(c->state.active_texture - GL_TEXTURE0, x, y, 0, 1); }
void glTexCoord3f(GLfloat x, GLfloat y, GLfloat z) { ffp_context_t* c = FFP; if (c) ffp_set_texcoord(c->state.active_texture - GL_TEXTURE0, x, y, z, 1); }
void glTexCoord4f(GLfloat x, GLfloat y, GLfloat z, GLfloat w) { ffp_context_t* c = FFP; if (c) ffp_set_texcoord(c->state.active_texture - GL_TEXTURE0, x, y, z, w); }
void glTexCoord1d(GLdouble x) { glTexCoord1f((float)x); }
void glTexCoord2d(GLdouble x, GLdouble y) { glTexCoord2f((float)x, (float)y); }
void glTexCoord3d(GLdouble x, GLdouble y, GLdouble z) { glTexCoord3f((float)x, (float)y, (float)z); }
void glTexCoord4d(GLdouble x, GLdouble y, GLdouble z, GLdouble w) { glTexCoord4f((float)x, (float)y, (float)z, (float)w); }
void glTexCoord1fv(const GLfloat* v) { glTexCoord1f(v[0]); }
void glTexCoord2fv(const GLfloat* v) { glTexCoord2f(v[0], v[1]); }
void glTexCoord3fv(const GLfloat* v) { glTexCoord3f(v[0], v[1], v[2]); }
void glTexCoord4fv(const GLfloat* v) { glTexCoord4f(v[0], v[1], v[2], v[3]); }

void glMultiTexCoord1f(GLenum target, GLfloat x) { ffp_set_texcoord((int)target - GL_TEXTURE0, x, 0, 0, 1); }
void glMultiTexCoord2f(GLenum target, GLfloat x, GLfloat y) { ffp_set_texcoord((int)target - GL_TEXTURE0, x, y, 0, 1); }
void glMultiTexCoord3f(GLenum target, GLfloat x, GLfloat y, GLfloat z) { ffp_set_texcoord((int)target - GL_TEXTURE0, x, y, z, 1); }
void glMultiTexCoord4f(GLenum target, GLfloat x, GLfloat y, GLfloat z, GLfloat w) { ffp_set_texcoord((int)target - GL_TEXTURE0, x, y, z, w); }
void glMultiTexCoord1fv(GLenum target, const GLfloat* v) { glMultiTexCoord1f(target, v[0]); }
void glMultiTexCoord2fv(GLenum target, const GLfloat* v) { glMultiTexCoord2f(target, v[0], v[1]); }
void glMultiTexCoord3fv(GLenum target, const GLfloat* v) { glMultiTexCoord3f(target, v[0], v[1], v[2]); }
void glMultiTexCoord4fv(GLenum target, const GLfloat* v) { glMultiTexCoord4f(target, v[0], v[1], v[2], v[3]); }
void glMultiTexCoord1d(GLenum target, GLdouble x) { glMultiTexCoord1f(target, (float)x); }
void glMultiTexCoord2d(GLenum target, GLdouble x, GLdouble y) { glMultiTexCoord2f(target, (float)x, (float)y); }
void glMultiTexCoord3d(GLenum target, GLdouble x, GLdouble y, GLdouble z) { glMultiTexCoord3f(target, (float)x, (float)y, (float)z); }
void glMultiTexCoord4d(GLenum target, GLdouble x, GLdouble y, GLdouble z, GLdouble w) { glMultiTexCoord4f(target, (float)x, (float)y, (float)z, (float)w); }

void glSecondaryColor3f(GLfloat r, GLfloat g, GLfloat b) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { float f[3] = { r, g, b }; ffp_record(c, 53, 0, 0, 0, f, 3); return; }
    c->state.current_secondary[0] = r; c->state.current_secondary[1] = g; c->state.current_secondary[2] = b;
}
void glSecondaryColor3fv(const GLfloat* v) { glSecondaryColor3f(v[0], v[1], v[2]); }
void glSecondaryColor3b(GLbyte r, GLbyte g, GLbyte b) { glSecondaryColor3f(r / 127.0f, g / 127.0f, b / 127.0f); }
void glSecondaryColor3d(GLdouble r, GLdouble g, GLdouble b) { glSecondaryColor3f((float)r, (float)g, (float)b); }
void glSecondaryColor3ub(GLubyte r, GLubyte g, GLubyte b) { glSecondaryColor3f(r / 255.0f, g / 255.0f, b / 255.0f); }
void glSecondaryColor3ubv(const GLubyte* v) { glSecondaryColor3ub(v[0], v[1], v[2]); }

void glFogCoordf(GLfloat f) {
    ffp_context_t* c = FFP;
    if (!c) return;
    FFP_MARK(c);
    if (c->recording) { float ff[1] = { f }; ffp_record(c, 54, 0, 0, 0, ff, 1); return; }
    c->state.current_fogcoord = f;
}
void glFogCoordd(GLdouble f) { glFogCoordf((float)f); }
void glFogCoordfv(const GLfloat* v) { glFogCoordf(v[0]); }

void glEdgeFlag(GLboolean f) {
    ffp_context_t* c = FFP;
    if (c) c->state.current_edgeflag = f ? 1 : 0;
}
void glEdgeFlagv(const GLboolean* f) { glEdgeFlag(*f); }

/* Rectangles are just immediate-mode quads. */
static void ffp_rect(float x1, float y1, float x2, float y2) {
    glBegin(GL_QUADS);
    glVertex2f(x1, y1);
    glVertex2f(x2, y1);
    glVertex2f(x2, y2);
    glVertex2f(x1, y2);
    glEnd();
}
void glRectf(GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2) { ffp_rect(x1, y1, x2, y2); }
void glRectd(GLdouble x1, GLdouble y1, GLdouble x2, GLdouble y2) { ffp_rect((float)x1, (float)y1, (float)x2, (float)y2); }
void glRecti(GLint x1, GLint y1, GLint x2, GLint y2) { ffp_rect((float)x1, (float)y1, (float)x2, (float)y2); }
void glRects(GLshort x1, GLshort y1, GLshort x2, GLshort y2) { ffp_rect(x1, y1, x2, y2); }
void glRectfv(const GLfloat* v1, const GLfloat* v2) { ffp_rect(v1[0], v1[1], v2[0], v2[1]); }
void glRectdv(const GLdouble* v1, const GLdouble* v2) { ffp_rect((float)v1[0], (float)v1[1], (float)v2[0], (float)v2[1]); }
void glRectiv(const GLint* v1, const GLint* v2) { ffp_rect((float)v1[0], (float)v1[1], (float)v2[0], (float)v2[1]); }
void glRectsv(const GLshort* v1, const GLshort* v2) { ffp_rect(v1[0], v1[1], v2[0], v2[1]); }

/* Vertex entry points. */
void ffp_vertex4(float x, float y, float z, float w) {
    ffp_context_t* c = FFP;
    float p[4];
    if (!c) return;
    p[0] = x; p[1] = y; p[2] = z; p[3] = w;
    if (c->recording) { ffp_record(c, 40, 0, 0, 0, p, 4); return; }
    ffp_imm_push(c, p);
}
void glVertex2f(GLfloat x, GLfloat y) { ffp_vertex4(x, y, 0, 1); }
void glVertex3f(GLfloat x, GLfloat y, GLfloat z) { ffp_vertex4(x, y, z, 1); }
void glVertex4f(GLfloat x, GLfloat y, GLfloat z, GLfloat w) { ffp_vertex4(x, y, z, w); }
void glVertex2d(GLdouble x, GLdouble y) { ffp_vertex4((float)x, (float)y, 0, 1); }
void glVertex3d(GLdouble x, GLdouble y, GLdouble z) { ffp_vertex4((float)x, (float)y, (float)z, 1); }
void glVertex4d(GLdouble x, GLdouble y, GLdouble z, GLdouble w) { ffp_vertex4((float)x, (float)y, (float)z, (float)w); }
void glVertex2i(GLint x, GLint y) { ffp_vertex4((float)x, (float)y, 0, 1); }
void glVertex3i(GLint x, GLint y, GLint z) { ffp_vertex4((float)x, (float)y, (float)z, 1); }
void glVertex4i(GLint x, GLint y, GLint z, GLint w) { ffp_vertex4((float)x, (float)y, (float)z, (float)w); }
void glVertex2s(GLshort x, GLshort y) { ffp_vertex4(x, y, 0, 1); }
void glVertex3s(GLshort x, GLshort y, GLshort z) { ffp_vertex4(x, y, z, 1); }
void glVertex4s(GLshort x, GLshort y, GLshort z, GLshort w) { ffp_vertex4(x, y, z, w); }
void glVertex2fv(const GLfloat* v) { ffp_vertex4(v[0], v[1], 0, 1); }
void glVertex3fv(const GLfloat* v) { ffp_vertex4(v[0], v[1], v[2], 1); }
void glVertex4fv(const GLfloat* v) { ffp_vertex4(v[0], v[1], v[2], v[3]); }
void glVertex2dv(const GLdouble* v) { glVertex2d(v[0], v[1]); }
void glVertex3dv(const GLdouble* v) { glVertex3d(v[0], v[1], v[2]); }
void glVertex4dv(const GLdouble* v) { glVertex4d(v[0], v[1], v[2], v[3]); }
void glVertex2iv(const GLint* v) { glVertex2i(v[0], v[1]); }
void glVertex3iv(const GLint* v) { glVertex3i(v[0], v[1], v[2]); }
void glVertex4iv(const GLint* v) { glVertex4i(v[0], v[1], v[2], v[3]); }
void glVertex2sv(const GLshort* v) { glVertex2s(v[0], v[1]); }
void glVertex3sv(const GLshort* v) { glVertex3s(v[0], v[1], v[2]); }
void glVertex4sv(const GLshort* v) { glVertex4s(v[0], v[1], v[2], v[3]); }
