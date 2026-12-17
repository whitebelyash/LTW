/**
 * Fixed-function pipeline internals shared between the FFP translation units.
 * For use under LGPL-3.0
 */

#ifndef POJAVLAUNCHER_FFP_INTERNAL_H
#define POJAVLAUNCHER_FFP_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

#include "ffp.h"
#include "egl.h"
#include "proc.h"
#include "env.h"

#define GL_GLEXT_PROTOTYPES
#include "GL/gl.h"
#include "GL/glext.h"

#ifndef FFP_PI
#define FFP_PI 3.14159265358979323846f
#endif

#ifndef GL_QUADS
#define GL_QUADS 0x0007
#endif
#ifndef GL_QUAD_STRIP
#define GL_QUAD_STRIP 0x0008
#endif
#ifndef GL_POLYGON
#define GL_POLYGON 0x0009
#endif

#define FFP_MAX_LIGHTS 8
#define FFP_MAX_TEX 4
#define FFP_MAX_CLIP 6
#define FFP_MAX_MATRIX_STACK 32
#define FFP_MAX_ATTRIB_STACK 16

/* Attribute locations used by the generated fixed-function program. */
#define FFP_LOC_POSITION   0
#define FFP_LOC_NORMAL     1
#define FFP_LOC_COLOR      2
#define FFP_LOC_SECONDARY  3
#define FFP_LOC_FOGCOORD   4
#define FFP_LOC_TEXCOORD0  5 /* + unit */

#define FFP_ARRAY_COUNT (5 + FFP_MAX_TEX)
#define FFP_TEX_MASK_COUNT (1 << FFP_MAX_TEX)

typedef struct {
    bool enabled;
    bool set;            /* a pointer was supplied for this array */
    GLint size;
    GLenum type;
    GLsizei stride;
    const void* ptr;
    GLuint buffer;       /* GL_ARRAY_BUFFER bound when ptr was supplied */
} ffp_pointer_t;

typedef struct {
    ffp_pointer_t ptr[FFP_ARRAY_COUNT];
    void* data[FFP_ARRAY_COUNT];
    GLuint vbo;
} ffp_arraysnap_t;

typedef struct {
    float ambient[4];
    float diffuse[4];
    float specular[4];
    float emission[4];
    float shininess;
} ffp_material_t;

typedef struct {
    int enabled[FFP_MAX_LIGHTS];
    int spotlight[FFP_MAX_LIGHTS];
    float position[FFP_MAX_LIGHTS][4];
    float ambient[FFP_MAX_LIGHTS][4];
    float diffuse[FFP_MAX_LIGHTS][4];
    float specular[FFP_MAX_LIGHTS][4];
    float spot_dir[FFP_MAX_LIGHTS][3];
    float spot_cos[FFP_MAX_LIGHTS];
    float spot_exp[FFP_MAX_LIGHTS];
    float atten[FFP_MAX_LIGHTS][3];
    float model_ambient[4];
    int two_side;
    int local_viewer;
} ffp_light_state_t;

typedef struct {
    int enabled[FFP_MAX_TEX];
    int target[FFP_MAX_TEX];     /* 0 = 2D, 1 = cube */
    int env_mode[FFP_MAX_TEX];
    float env_color[FFP_MAX_TEX][4];
    int gen_mode[4][FFP_MAX_TEX];          /* [s/t/r/q][unit] */
    int gen_enabled[4][FFP_MAX_TEX];
    float gen_object[4][FFP_MAX_TEX][4];   /* [comp][unit][4] */
    float gen_eye[4][FFP_MAX_TEX][4];
} ffp_texture_state_t;

typedef struct {
    /* matrices */
    int matrix_mode;
    float modelview[16];
    float projection[16];
    float texture[FFP_MAX_TEX][16];
    float modelview_stack[FFP_MAX_MATRIX_STACK][16];
    int modelview_top;
    float projection_stack[FFP_MAX_MATRIX_STACK][16];
    int projection_top;
    float texture_stack[FFP_MAX_TEX][FFP_MAX_MATRIX_STACK][16];
    int texture_top[FFP_MAX_TEX];

    /* current vertex state */
    float current_color[4];
    float current_normal[3];
    float current_secondary[4];
    float current_texcoord[FFP_MAX_TEX][4];
    float current_fogcoord;
    unsigned int current_edgeflag;

    /* client arrays */
    ffp_pointer_t vertex_array;
    ffp_pointer_t normal_array;
    ffp_pointer_t color_array;
    ffp_pointer_t secondary_array;
    ffp_pointer_t fog_array;
    ffp_pointer_t texcoord_array[FFP_MAX_TEX];
    int client_active_texture;
    int active_texture;

    /* lighting */
    int lighting;
    int num_lights;
    int color_material;
    int color_material_face;
    int color_material_mode;
    int shade_model; /* 0 = flat, 1 = smooth */
    int color_sum;
    int normalize;
    int rescale_normal;
    float rescale_factor;
    ffp_material_t material_front;
    ffp_material_t material_back;
    ffp_light_state_t light;

    /* fog */
    int fog_enabled;
    int fog_mode; /* 0 = linear, 1 = exp, 2 = exp2 */
    float fog_color[4];
    float fog_start;
    float fog_end;
    float fog_density;
    int fog_coord_src; /* GL_FOG_COORD */

    /* alpha test */
    int alpha_test;
    int alpha_func;
    float alpha_ref;

    /* textures */
    ffp_texture_state_t tex;

    /* clip planes */
    int clip_enabled[FFP_MAX_CLIP];
    float clip_plane[FFP_MAX_CLIP][4];
    float clip_plane_object[FFP_MAX_CLIP][4];
    int num_clip_planes;

    /* fixed function misc caps (tracked but largely ignored) */
    int line_smooth;
    int polygon_smooth;
    int polygon_stipple;

    /* immediate mode */
    int in_begin_marker;
    GLenum begin_mode;
} ffp_state_t;

typedef struct {
    float position[4];
    float normal[3];
    float color[4];
    float secondary[4];
    float fogcoord;
    float texcoord[FFP_MAX_TEX][4];
} ffp_vert_t;

/* Display list command. */
typedef struct {
    int op;
    int i0, i1, i2, i3;
    uintptr_t uptr;
    GLuint buf;
    void* snap;
    float f[16];
} ffp_cmd_t;

typedef struct {
    bool used;
    ffp_cmd_t* cmds;
    int count;
    int capacity;
} ffp_dlist_t;

typedef struct {
    GLint modelView;
    GLint projection;
    GLint normalMatrix;
    GLint normalize;
    GLint lighting;
    GLint numLights;
    GLint lightEnabled;
    GLint lightSpot;
    GLint lightPosition;
    GLint lightAmbient;
    GLint lightDiffuse;
    GLint lightSpecular;
    GLint lightSpotDir;
    GLint lightSpotCos;
    GLint lightSpotExp;
    GLint lightAtten;
    GLint matAmbient;
    GLint matDiffuse;
    GLint matSpecular;
    GLint matEmission;
    GLint matShininess;
    GLint matBackAmbient;
    GLint matBackDiffuse;
    GLint matBackSpecular;
    GLint matBackEmission;
    GLint matBackShininess;
    GLint globalAmbient;
    GLint localViewer;
    GLint twoSided;
    GLint colorMaterial;
    GLint colorMaterialFace;
    GLint colorMaterialMode;
    GLint colorSum;
    GLint fogEnabled;
    GLint fogCoordEnabled;
    GLint fogMode;
    GLint fogStart;
    GLint fogEnd;
    GLint fogDensity;
    GLint fogColor;
    GLint texEnabled;
    GLint texTarget;
    GLint texMatrix;
    GLint texGenS;
    GLint texGenT;
    GLint texGenR;
    GLint texGenQ;
    GLint texGenObjS;
    GLint texGenObjT;
    GLint texGenObjR;
    GLint texGenObjQ;
    GLint texGenEyeS;
    GLint texGenEyeT;
    GLint texGenEyeR;
    GLint texGenEyeQ;
    GLint envMode;
    GLint envColor;
    GLint alphaTest;
    GLint alphaFunc;
    GLint alphaRef;
    GLint numClipPlanes;
    GLint clipPlanes;
    GLint tex2D[FFP_MAX_TEX];
    GLint texCube[FFP_MAX_TEX];
} ffp_uniforms_t;

typedef struct {
    bool valid;
    bool enabled[FFP_ARRAY_COUNT];
    ffp_pointer_t ptr[FFP_ARRAY_COUNT];
    bool ptr_valid[FFP_ARRAY_COUNT];
    bool const_valid[FFP_ARRAY_COUNT];
    float const_val[FFP_ARRAY_COUNT][4];
} ffp_attr_cache_t;

#define FFP_U_MV         (1u << 0)
#define FFP_U_PROJ       (1u << 1)
#define FFP_U_TEXMAT     (1u << 2)
#define FFP_U_NORMALIZE  (1u << 3)
#define FFP_U_LIGHTING   (1u << 4)
#define FFP_U_FOG        (1u << 5)
#define FFP_U_TEXENV     (1u << 6)
#define FFP_U_ALPHA      (1u << 7)
#define FFP_U_CLIP       (1u << 8)
#define FFP_U_SAMPLERS   (1u << 9)
#define FFP_U_ALL        0x3FFFu

typedef struct {
    ffp_state_t state;
    bool ff_in_use;
    GLuint program;
    ffp_uniforms_t loc;
    bool program_failed;
    GLuint program_cache[FFP_TEX_MASK_COUNT];
    ffp_uniforms_t loc_cache[FFP_TEX_MASK_COUNT];
    bool program_failed_cache[FFP_TEX_MASK_COUNT];
    uint32_t uniform_dirty;
    GLuint uniform_program;
    ffp_attr_cache_t attr_cache;

    GLuint imm_vbo;
    ffp_vert_t* imm_verts;
    int imm_count;
    int imm_capacity;

    GLuint quad_ibos[3];
    int quad_ibo_caps[3];
    GLuint stream_ibo;
    GLuint* idx_scratch;
    int idx_capacity;

    ffp_dlist_t* dlists;
    int dlists_capacity;

    bool recording;
    bool record_execute;
    int record_list;
    GLuint list_base;
    ffp_pointer_t rec_arrays[FFP_ARRAY_COUNT];
    int rec_client_active_texture;

    ffp_state_t* attrib_stack;
    int attrib_stack_top;
    int attrib_stack_capacity;
    ffp_state_t* client_stack;
    int client_stack_top;
    int client_stack_capacity;
} ffp_context_t;

#define FFP (current_context ? (ffp_context_t*)current_context->ffp : NULL)
#define FFP_MARK(c) do { if (c) (c)->ff_in_use = true; } while (0)
/* State-only setters mark uniforms dirty but must not switch a shader-based
 * application into the FFP draw path; geometry entry points use FFP_MARK. */
#define FFP_DIRTY(c, bits) do { if (c) (c)->uniform_dirty |= (bits); } while (0)

#define FFP_TRACE(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

/* Trace / pixel probe (ffp_trace.c) */
extern unsigned long ffp_draw_count;
extern int trace_draws_left;
extern int trace_nocolor_left;
extern int trace_lit_left;
extern const char* ffp_entry;
extern GLenum ffp_entry_mode;
extern GLsizei ffp_entry_count;
bool ffp_trace_on(void);
void ffp_trace_err(const char* where);
void ffp_trace_drain(void);
void ffp_trace_current_program(GLuint want);
void ffp_trace_glerror(GLenum mode, GLsizei count);
void ffp_trace_note(const char* fmt, int a, int b);
void ffp_trace_ptr(const char* label, const void* ap);
void ffp_probe_arm(const char* entry);
void ffp_probe_sample(void);
void ffp_probe_report(void);

/* Math / defaults (ffp_math.c) */
float ffp_clampf(float v, float lo, float hi);
void mat4_identity(float* m);
void mat4_copy(float* dst, const float* src);
void mat4_transpose(float* out, const float* a);
void mat3_normal_matrix(const float* m, float* out);
void mat4_transform_plane_eye(const float* m, const float* p, float* out);
void mat4_ortho(float* m, double l, double r, double b, double t, double n, double f);
void mat4_frustum(float* m, double l, double r, double b, double t, double n, double f);
void mat4_apply(float* m, const float* n);
void ffp_state_default(ffp_state_t* s);

/* Core state (ffp_core.c) */
ffp_context_t* ffp_ensure(void);
ffp_pointer_t* ffp_state_array_slot(ffp_state_t* s, int kind);
void ffp_push_state(ffp_context_t* c, bool client);
void ffp_pop_state(ffp_context_t* c, bool client);

/* Shader / uniforms (ffp_shader.c) */
void ffp_ensure_program(ffp_context_t* c);
void ffp_upload_uniforms(ffp_context_t* c, uint32_t mask);

/* Draw path (ffp_draw.c) */
int ffp_type_size(GLenum type);
void ffp_apply_arrays(ffp_context_t* c);
void ffp_imm_push(ffp_context_t* c, const float* pos);
void ffp_imm_flush(ffp_context_t* c);
ffp_arraysnap_t* ffp_capture_arrays(ffp_context_t* c, GLint first, GLsizei count);
void ffp_replay_snap_draw(ffp_context_t* c, const ffp_arraysnap_t* snap, GLenum mode, GLsizei count);

/* Display lists (ffp_display_list.c) */
void ffp_record_full(ffp_context_t* c, int op, int i0, int i1, int i2, int i3,
                     uintptr_t uptr, GLuint buf, void* snap,
                     const float* f, int nf);
void ffp_record(ffp_context_t* c, int op, int i0, int i1, int i2, const float* f, int nf);
void ffp_dlist_clear(ffp_dlist_t* dl, bool delete_gpu);

/* Matrix / immediate-mode helpers shared with display lists (ffp_matrix.c) */
void ffp_vertex4(float x, float y, float z, float w);
void ffp_set_color4(float r, float g, float b, float a);
void ffp_set_normal3(float x, float y, float z);
void ffp_set_texcoord(int unit, float x, float y, float z, float w);

/* Lighting / material / texture state setter helpers shared with display lists */
void ffp_light_common(GLenum light, GLenum pname, const float* params);
void ffp_light_model_common(GLenum pname, const float* params);
void ffp_material_common(GLenum face, GLenum pname, const float* params);
void ffp_texenv_common(GLenum target, GLenum pname, const float* params);
void ffp_texgen_common(GLenum coord, GLenum pname, const float* params);
void ffp_fog_common(GLenum pname, const float* params);

#endif /* POJAVLAUNCHER_FFP_INTERNAL_H */
