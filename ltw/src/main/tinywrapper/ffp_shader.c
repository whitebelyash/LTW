#include "ffp_internal.h"

static const char* FFP_VERTEX_SHADER =
"#version 300 es\n"
"precision highp float;\n"
"precision highp int;\n"
"const int MAX_LIGHTS = 8;\n"
"const int MAX_TEX = 4;\n"
"uniform mat4 uModelView;\n"
"uniform mat4 uProjection;\n"
"uniform mat3 uNormalMatrix;\n"
"uniform bool uNormalize;\n"
"uniform bool uColorSum;\n"
"uniform bool uFogCoordEnabled;\n"
"uniform bool uTexEnabled[MAX_TEX];\n"
"uniform mat4 uTexMatrix[MAX_TEX];\n"
"uniform int uTexGenS[MAX_TEX];\n"
"uniform int uTexGenT[MAX_TEX];\n"
"uniform int uTexGenR[MAX_TEX];\n"
"uniform int uTexGenQ[MAX_TEX];\n"
"uniform vec4 uTexGenObjS[MAX_TEX];\n"
"uniform vec4 uTexGenObjT[MAX_TEX];\n"
"uniform vec4 uTexGenObjR[MAX_TEX];\n"
"uniform vec4 uTexGenObjQ[MAX_TEX];\n"
"uniform vec4 uTexGenEyeS[MAX_TEX];\n"
"uniform vec4 uTexGenEyeT[MAX_TEX];\n"
"uniform vec4 uTexGenEyeR[MAX_TEX];\n"
"uniform vec4 uTexGenEyeQ[MAX_TEX];\n"
"uniform int uNumClipPlanes;\n"
"uniform vec4 uClipPlanes[6];\n"
"in vec4 aPosition;\n"
"in vec3 aNormal;\n"
"in vec4 aColor;\n"
"in vec4 aSecondaryColor;\n"
"in float aFogCoord;\n"
"in vec4 aTexCoord0;\n"
"in vec4 aTexCoord1;\n"
"in vec4 aTexCoord2;\n"
"in vec4 aTexCoord3;\n"
"out vec4 vColor;\n"
"out vec4 vSecondary;\n"
"out float vFogFragCoord;\n"
"out vec4 vTexCoord[MAX_TEX];\n"
"out float vClipDist[6];\n"
"out vec4 vEyePos;\n"
"out vec3 vNormal;\n"
"float genOne(int comp, int mode, vec4 objPlane, vec4 eyePlane, vec4 objPos, vec4 eyePos, vec3 N, vec3 view) {\n"
"  if (mode == 1) return dot(objPlane, objPos);\n"
"  if (mode == 2) return dot(eyePlane, eyePos);\n"
"  vec3 r = reflect(-view, N);\n"
"  if (mode == 3) {\n"
"    float m = 2.0 * sqrt(max(r.x*r.x + r.y*r.y + (r.z+1.0)*(r.z+1.0), 1e-6));\n"
"    if (comp == 0) return r.x / m + 0.5;\n"
"    if (comp == 1) return r.y / m + 0.5;\n"
"    return 0.0;\n"
"  }\n"
"  if (mode == 4) {\n"
"    if (comp == 0) return r.x;\n"
"    if (comp == 1) return r.y;\n"
"    if (comp == 2) return r.z;\n"
"    return 1.0;\n"
"  }\n"
"  if (mode == 5) {\n"
"    if (comp == 0) return N.x;\n"
"    if (comp == 1) return N.y;\n"
"    if (comp == 2) return N.z;\n"
"    return 1.0;\n"
"  }\n"
"  if (mode == 3 && comp == 3) return 1.0;\n"
"  return 0.0;\n"
"}\n"
"void main() {\n"
"  vec4 objPos = aPosition;\n"
"  vec4 eyePos = uModelView * objPos;\n"
"  vec3 N = uNormalMatrix * aNormal;\n"
"  N = uNormalize ? normalize(N) : N;\n"
"  /* Lighting runs per fragment so that gl_FrontFacing is available for the\n"
"     GL_TWO_SIDE normal flip. Only the inputs it needs are interpolated. */\n"
"  vEyePos = eyePos;\n"
"  vNormal = N;\n"
"  vFogFragCoord = uFogCoordEnabled ? aFogCoord : -eyePos.z;\n"
"  vColor = clamp(aColor, 0.0, 1.0);\n"
"  vSecondary = uColorSum ? aSecondaryColor : vec4(0.0);\n"
"  vec3 viewDir = normalize(-eyePos.xyz);\n"
"  vec3 Nn_l = normalize(N);\n"
"  vec4 tc;\n"
"  tc = aTexCoord0;\n"
"  if (uTexGenS[0] != 0) tc.x = genOne(0, uTexGenS[0], uTexGenObjS[0], uTexGenEyeS[0], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenT[0] != 0) tc.y = genOne(1, uTexGenT[0], uTexGenObjT[0], uTexGenEyeT[0], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenR[0] != 0) tc.z = genOne(2, uTexGenR[0], uTexGenObjR[0], uTexGenEyeR[0], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenQ[0] != 0) tc.w = genOne(3, uTexGenQ[0], uTexGenObjQ[0], uTexGenEyeQ[0], objPos, eyePos, Nn_l, viewDir);\n"
"  vTexCoord[0] = uTexMatrix[0] * tc;\n"
"  tc = aTexCoord1;\n"
"  if (uTexGenS[1] != 0) tc.x = genOne(0, uTexGenS[1], uTexGenObjS[1], uTexGenEyeS[1], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenT[1] != 0) tc.y = genOne(1, uTexGenT[1], uTexGenObjT[1], uTexGenEyeT[1], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenR[1] != 0) tc.z = genOne(2, uTexGenR[1], uTexGenObjR[1], uTexGenEyeR[1], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenQ[1] != 0) tc.w = genOne(3, uTexGenQ[1], uTexGenObjQ[1], uTexGenEyeQ[1], objPos, eyePos, Nn_l, viewDir);\n"
"  vTexCoord[1] = uTexMatrix[1] * tc;\n"
"  tc = aTexCoord2;\n"
"  if (uTexGenS[2] != 0) tc.x = genOne(0, uTexGenS[2], uTexGenObjS[2], uTexGenEyeS[2], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenT[2] != 0) tc.y = genOne(1, uTexGenT[2], uTexGenObjT[2], uTexGenEyeT[2], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenR[2] != 0) tc.z = genOne(2, uTexGenR[2], uTexGenObjR[2], uTexGenEyeR[2], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenQ[2] != 0) tc.w = genOne(3, uTexGenQ[2], uTexGenObjQ[2], uTexGenEyeQ[2], objPos, eyePos, Nn_l, viewDir);\n"
"  vTexCoord[2] = uTexMatrix[2] * tc;\n"
"  tc = aTexCoord3;\n"
"  if (uTexGenS[3] != 0) tc.x = genOne(0, uTexGenS[3], uTexGenObjS[3], uTexGenEyeS[3], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenT[3] != 0) tc.y = genOne(1, uTexGenT[3], uTexGenObjT[3], uTexGenEyeT[3], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenR[3] != 0) tc.z = genOne(2, uTexGenR[3], uTexGenObjR[3], uTexGenEyeR[3], objPos, eyePos, Nn_l, viewDir);\n"
"  if (uTexGenQ[3] != 0) tc.w = genOne(3, uTexGenQ[3], uTexGenObjQ[3], uTexGenEyeQ[3], objPos, eyePos, Nn_l, viewDir);\n"
"  vTexCoord[3] = uTexMatrix[3] * tc;\n"
"  vClipDist[0] = (0 < uNumClipPlanes) ? dot(uClipPlanes[0], eyePos) : 1.0;\n"
"  vClipDist[1] = (1 < uNumClipPlanes) ? dot(uClipPlanes[1], eyePos) : 1.0;\n"
"  vClipDist[2] = (2 < uNumClipPlanes) ? dot(uClipPlanes[2], eyePos) : 1.0;\n"
"  vClipDist[3] = (3 < uNumClipPlanes) ? dot(uClipPlanes[3], eyePos) : 1.0;\n"
"  vClipDist[4] = (4 < uNumClipPlanes) ? dot(uClipPlanes[4], eyePos) : 1.0;\n"
"  vClipDist[5] = (5 < uNumClipPlanes) ? dot(uClipPlanes[5], eyePos) : 1.0;\n"
"  gl_Position = uProjection * eyePos;\n"
"}\n";

static const char* FFP_FRAGMENT_SHADER_FIXED =
"#version 300 es\n"
"precision highp float;\n"
"precision highp int;\n"
"const int MAX_LIGHTS = 8;\n"
"in vec4 vColor;\n"
"in vec4 vSecondary;\n"
"in float vFogFragCoord;\n"
"in vec4 vTexCoord[4];\n"
"in float vClipDist[6];\n"
"in vec4 vEyePos;\n"
"in vec3 vNormal;\n"
"uniform bool uNormalize;\n"
"uniform bool uTexEnabled[4];\n"
"#if FFP_TEX0_CUBE\n"
"uniform samplerCube uTexCube0;\n"
"#else\n"
"uniform sampler2D uTex2D0;\n"
"#endif\n"
"#if FFP_TEX1_CUBE\n"
"uniform samplerCube uTexCube1;\n"
"#else\n"
"uniform sampler2D uTex2D1;\n"
"#endif\n"
"#if FFP_TEX2_CUBE\n"
"uniform samplerCube uTexCube2;\n"
"#else\n"
"uniform sampler2D uTex2D2;\n"
"#endif\n"
"#if FFP_TEX3_CUBE\n"
"uniform samplerCube uTexCube3;\n"
"#else\n"
"uniform sampler2D uTex2D3;\n"
"#endif\n"
"uniform int uEnvMode[4];\n"
"uniform vec4 uEnvColor[4];\n"
"uniform bool uAlphaTest;\n"
"uniform int uAlphaFunc;\n"
"uniform float uAlphaRef;\n"
"uniform bool uFogEnabled;\n"
"uniform int uFogMode;\n"
"uniform float uFogStart;\n"
"uniform float uFogEnd;\n"
"uniform float uFogDensity;\n"
"uniform vec4 uFogColor;\n"
"uniform int uNumClipPlanes;\n"
"uniform bool uLighting;\n"
"uniform bool uTwoSided;\n"
"uniform bool uLocalViewer;\n"
"uniform bool uColorMaterial;\n"
"uniform int uColorMaterialMode;\n"
"uniform int uNumLights;\n"
"uniform bool uLightEnabled[MAX_LIGHTS];\n"
"uniform bool uLightSpot[MAX_LIGHTS];\n"
"uniform vec4 uLightPosition[MAX_LIGHTS];\n"
"uniform vec4 uLightAmbient[MAX_LIGHTS];\n"
"uniform vec4 uLightDiffuse[MAX_LIGHTS];\n"
"uniform vec4 uLightSpecular[MAX_LIGHTS];\n"
"uniform vec3 uLightSpotDir[MAX_LIGHTS];\n"
"uniform float uLightSpotCos[MAX_LIGHTS];\n"
"uniform float uLightSpotExp[MAX_LIGHTS];\n"
"uniform vec3 uLightAtten[MAX_LIGHTS];\n"
"uniform vec4 uMatAmbient;\n"
"uniform vec4 uMatDiffuse;\n"
"uniform vec4 uMatSpecular;\n"
"uniform vec4 uMatEmission;\n"
"uniform float uMatShininess;\n"
"uniform vec4 uMatBackAmbient;\n"
"uniform vec4 uMatBackDiffuse;\n"
"uniform vec4 uMatBackSpecular;\n"
"uniform vec4 uMatBackEmission;\n"
"uniform float uMatBackShininess;\n"
"uniform int uColorMaterialFace;\n"
"uniform vec4 uGlobalAmbient;\n"
"out vec4 fragColor;\n"
"#if FFP_TEX0_CUBE\n"
"vec4 sampleTex0(vec4 tc) { return texture(uTexCube0, tc.xyz); }\n"
"#else\n"
"vec4 sampleTex0(vec4 tc) { return texture(uTex2D0, tc.xy / tc.w); }\n"
"#endif\n"
"#if FFP_TEX1_CUBE\n"
"vec4 sampleTex1(vec4 tc) { return texture(uTexCube1, tc.xyz); }\n"
"#else\n"
"vec4 sampleTex1(vec4 tc) { return texture(uTex2D1, tc.xy / tc.w); }\n"
"#endif\n"
"#if FFP_TEX2_CUBE\n"
"vec4 sampleTex2(vec4 tc) { return texture(uTexCube2, tc.xyz); }\n"
"#else\n"
"vec4 sampleTex2(vec4 tc) { return texture(uTex2D2, tc.xy / tc.w); }\n"
"#endif\n"
"#if FFP_TEX3_CUBE\n"
"vec4 sampleTex3(vec4 tc) { return texture(uTexCube3, tc.xyz); }\n"
"#else\n"
"vec4 sampleTex3(vec4 tc) { return texture(uTex2D3, tc.xy / tc.w); }\n"
"#endif\n"
"vec4 applyEnv(vec4 c, vec4 t, int mode, vec4 envColor) {\n"
"  if (mode == 0x2100) return c * t;\n"
"  else if (mode == 0x2101) return vec4(mix(c.rgb, t.rgb, t.a), c.a);\n"
"  else if (mode == 0x1E01) return t;\n"
"  else if (mode == 0x0104) return vec4(c.rgb + t.rgb, c.a * t.a);\n"
"  else if (mode == 0x0BE2) return vec4(mix(c.rgb, envColor.rgb, t.rgb), c.a * t.a);\n"
"  return c * t;\n"
"}\n"
"void main() {\n"
"  vec4 color = vColor;\n"
"  if (uLighting) {\n"
"    vec3 P = vEyePos.xyz;\n"
"    vec3 N = uNormalize ? normalize(vNormal) : vNormal;\n"
"    /* GL_TWO_SIDE lights back faces with the normal reversed and the back\n"
"       material. Without this anything seen from behind (the first person\n"
"       hand, entity back faces) is lit by a normal pointing away. */\n"
"    bool backFace = uTwoSided && !gl_FrontFacing;\n"
"    if (backFace) N = -N;\n"
"    vec4 matAmb = uMatAmbient;\n"
"    vec4 matDif = uMatDiffuse;\n"
"    vec4 matSpec = uMatSpecular;\n"
"    vec4 matEmis = uMatEmission;\n"
"    float matShin = uMatShininess;\n"
"    vec4 backAmb = uMatBackAmbient;\n"
"    vec4 backDif = uMatBackDiffuse;\n"
"    vec4 backSpec = uMatBackSpecular;\n"
"    vec4 backEmis = uMatBackEmission;\n"
"    float backShin = uMatBackShininess;\n"
"    if (uColorMaterial) {\n"
"      bool fronts = (uColorMaterialFace == 0x0404 || uColorMaterialFace == 0x0408);\n"
"      bool backs = (uColorMaterialFace == 0x0405 || uColorMaterialFace == 0x0408);\n"
"      if (uColorMaterialMode == 0x1200) {\n"
"        if (fronts) matAmb = color;\n"
"        if (backs) backAmb = color;\n"
"      } else if (uColorMaterialMode == 0x1201) {\n"
"        if (fronts) matDif = color;\n"
"        if (backs) backDif = color;\n"
"      } else if (uColorMaterialMode == 0x1202) {\n"
"        if (fronts) matSpec = color;\n"
"        if (backs) backSpec = color;\n"
"      } else if (uColorMaterialMode == 0x1600) {\n"
"        if (fronts) matEmis = color;\n"
"        if (backs) backEmis = color;\n"
"      } else {\n"
"        if (fronts) { matAmb = color; matDif = color; }\n"
"        if (backs) { backAmb = color; backDif = color; }\n"
"      }\n"
"    }\n"
"    if (backFace) {\n"
"      matAmb = backAmb; matDif = backDif; matSpec = backSpec;\n"
"      matEmis = backEmis; matShin = backShin;\n"
"    }\n"
"    vec3 V = uLocalViewer ? normalize(-P) : vec3(0.0, 0.0, 1.0);\n"
"    vec4 accum = uGlobalAmbient * matAmb + matEmis;\n"
"#define LIGHT_BLOCK(I) \\\n"
"    if (I < uNumLights && uLightEnabled[I]) { \\\n"
"      vec4 lp = uLightPosition[I]; \\\n"
"      vec3 L; float atten = 1.0; \\\n"
"      if (lp.w == 0.0) { L = normalize(lp.xyz); } \\\n"
"      else { vec3 d = lp.xyz - P; float dist = length(d); \\\n"
"        L = d / max(dist, 1e-6); \\\n"
"        atten = 1.0 / max(dot(uLightAtten[I], vec3(1.0, dist, dist*dist)), 1e-6); } \\\n"
"      if (uLightSpot[I]) { float spot = dot(normalize(-L), normalize(uLightSpotDir[I])); \\\n"
"        if (spot < uLightSpotCos[I]) atten = 0.0; \\\n"
"        else atten *= pow(max(spot, 0.0), uLightSpotExp[I]); } \\\n"
"      float ndl = max(dot(N, L), 0.0); \\\n"
"      accum += (uLightAmbient[I] * matAmb + uLightDiffuse[I] * matDif * ndl) * atten; \\\n"
"      if (ndl > 0.0) { vec3 H = normalize(L + V); \\\n"
"        float spec = pow(max(dot(N, H), 0.0), max(matShin, 1e-4)); \\\n"
"        accum.rgb += (uLightSpecular[I].rgb * matSpec.rgb * spec) * atten; } \\\n"
"    }\n"
"  LIGHT_BLOCK(0)\n"
"  LIGHT_BLOCK(1)\n"
"  LIGHT_BLOCK(2)\n"
"  LIGHT_BLOCK(3)\n"
"  LIGHT_BLOCK(4)\n"
"  LIGHT_BLOCK(5)\n"
"  LIGHT_BLOCK(6)\n"
"  LIGHT_BLOCK(7)\n"
"#undef LIGHT_BLOCK\n"
"    accum.a = matDif.a;\n"
"    color = clamp(accum, 0.0, 1.0);\n"
"  }\n"
"  color.rgb += vSecondary.rgb;\n"
"  if (uTexEnabled[0]) color = applyEnv(color, sampleTex0(vTexCoord[0]), uEnvMode[0], uEnvColor[0]);\n"
"  if (uTexEnabled[1]) color = applyEnv(color, sampleTex1(vTexCoord[1]), uEnvMode[1], uEnvColor[1]);\n"
"  if (uTexEnabled[2]) color = applyEnv(color, sampleTex2(vTexCoord[2]), uEnvMode[2], uEnvColor[2]);\n"
"  if (uTexEnabled[3]) color = applyEnv(color, sampleTex3(vTexCoord[3]), uEnvMode[3], uEnvColor[3]);\n"
"  if (uFogEnabled) {\n"
"    float d = abs(vFogFragCoord);\n"
"    float f;\n"
"    if (uFogMode == 0x2601) f = clamp((uFogEnd - d) / max(uFogEnd - uFogStart, 1e-6), 0.0, 1.0);\n"
"    else if (uFogMode == 0x0800) f = exp(-uFogDensity * d);\n"
"    else { float z = uFogDensity * d; f = exp(-z * z); }\n"
"    color.rgb = mix(uFogColor.rgb, color.rgb, f);\n"
"  }\n"
"  if (uAlphaTest) {\n"
"    float a = color.a;\n"
"    bool pass = true;\n"
"    if (uAlphaFunc == 0x0200) pass = false;\n"
"    else if (uAlphaFunc == 0x0201) pass = a < uAlphaRef;\n"
"    else if (uAlphaFunc == 0x0202) pass = a == uAlphaRef;\n"
"    else if (uAlphaFunc == 0x0203) pass = a <= uAlphaRef;\n"
"    else if (uAlphaFunc == 0x0204) pass = a > uAlphaRef;\n"
"    else if (uAlphaFunc == 0x0205) pass = a != uAlphaRef;\n"
"    else if (uAlphaFunc == 0x0206) pass = a >= uAlphaRef;\n"
"    if (!pass) discard;\n"
"  }\n"
"  if (uNumClipPlanes > 0) {\n"
"    if (vClipDist[0] < 0.0) discard;\n"
"    if (uNumClipPlanes > 1 && vClipDist[1] < 0.0) discard;\n"
"    if (uNumClipPlanes > 2 && vClipDist[2] < 0.0) discard;\n"
"    if (uNumClipPlanes > 3 && vClipDist[3] < 0.0) discard;\n"
"    if (uNumClipPlanes > 4 && vClipDist[4] < 0.0) discard;\n"
"    if (uNumClipPlanes > 5 && vClipDist[5] < 0.0) discard;\n"
"  }\n"
"  fragColor = color;\n"
"}\n";

/* ------------------------------------------------------------------------- */
/* Program creation                                                          */
/* ------------------------------------------------------------------------- */

static GLuint ffp_compile(GLenum type, const char* src) {
    GLuint shader = es3_functions.glCreateShader(type);
    if (!shader) return 0;
    const GLchar* s = src;
    es3_functions.glShaderSource(shader, 1, &s, NULL);
    es3_functions.glCompileShader(shader);
    GLint status = GL_FALSE;
    es3_functions.glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status != GL_TRUE) {
        GLint len = 0;
        es3_functions.glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
        if (len > 1) {
            char* log = malloc(len);
            es3_functions.glGetShaderInfoLog(shader, len, NULL, log);
            printf("LTW-FFP: shader compile failed: %s\n", log);
        fflush(stdout);
            free(log);
        }
        es3_functions.glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static void ffp_get_uniforms(ffp_context_t* c) {
    GLuint p = c->program;
    ffp_uniforms_t* l = &c->loc;
    char name[64];
    int i;
    l->modelView = es3_functions.glGetUniformLocation(p, "uModelView");
    l->projection = es3_functions.glGetUniformLocation(p, "uProjection");
    l->normalMatrix = es3_functions.glGetUniformLocation(p, "uNormalMatrix");
    l->normalize = es3_functions.glGetUniformLocation(p, "uNormalize");
    l->lighting = es3_functions.glGetUniformLocation(p, "uLighting");
    l->numLights = es3_functions.glGetUniformLocation(p, "uNumLights");
    l->lightEnabled = es3_functions.glGetUniformLocation(p, "uLightEnabled");
    l->lightSpot = es3_functions.glGetUniformLocation(p, "uLightSpot");
    l->lightPosition = es3_functions.glGetUniformLocation(p, "uLightPosition");
    l->lightAmbient = es3_functions.glGetUniformLocation(p, "uLightAmbient");
    l->lightDiffuse = es3_functions.glGetUniformLocation(p, "uLightDiffuse");
    l->lightSpecular = es3_functions.glGetUniformLocation(p, "uLightSpecular");
    l->lightSpotDir = es3_functions.glGetUniformLocation(p, "uLightSpotDir");
    l->lightSpotCos = es3_functions.glGetUniformLocation(p, "uLightSpotCos");
    l->lightSpotExp = es3_functions.glGetUniformLocation(p, "uLightSpotExp");
    l->lightAtten = es3_functions.glGetUniformLocation(p, "uLightAtten");
    l->matAmbient = es3_functions.glGetUniformLocation(p, "uMatAmbient");
    l->matDiffuse = es3_functions.glGetUniformLocation(p, "uMatDiffuse");
    l->matSpecular = es3_functions.glGetUniformLocation(p, "uMatSpecular");
    l->matEmission = es3_functions.glGetUniformLocation(p, "uMatEmission");
    l->matShininess = es3_functions.glGetUniformLocation(p, "uMatShininess");
    l->matBackAmbient = es3_functions.glGetUniformLocation(p, "uMatBackAmbient");
    l->matBackDiffuse = es3_functions.glGetUniformLocation(p, "uMatBackDiffuse");
    l->matBackSpecular = es3_functions.glGetUniformLocation(p, "uMatBackSpecular");
    l->matBackEmission = es3_functions.glGetUniformLocation(p, "uMatBackEmission");
    l->matBackShininess = es3_functions.glGetUniformLocation(p, "uMatBackShininess");
    l->globalAmbient = es3_functions.glGetUniformLocation(p, "uGlobalAmbient");
    l->localViewer = es3_functions.glGetUniformLocation(p, "uLocalViewer");
    l->twoSided = es3_functions.glGetUniformLocation(p, "uTwoSided");
    l->colorMaterial = es3_functions.glGetUniformLocation(p, "uColorMaterial");
    l->colorMaterialFace = es3_functions.glGetUniformLocation(p, "uColorMaterialFace");
    l->colorMaterialMode = es3_functions.glGetUniformLocation(p, "uColorMaterialMode");
    l->colorSum = es3_functions.glGetUniformLocation(p, "uColorSum");
    l->fogEnabled = es3_functions.glGetUniformLocation(p, "uFogEnabled");
    l->fogCoordEnabled = es3_functions.glGetUniformLocation(p, "uFogCoordEnabled");
    l->fogMode = es3_functions.glGetUniformLocation(p, "uFogMode");
    l->fogStart = es3_functions.glGetUniformLocation(p, "uFogStart");
    l->fogEnd = es3_functions.glGetUniformLocation(p, "uFogEnd");
    l->fogDensity = es3_functions.glGetUniformLocation(p, "uFogDensity");
    l->fogColor = es3_functions.glGetUniformLocation(p, "uFogColor");
    l->texEnabled = es3_functions.glGetUniformLocation(p, "uTexEnabled");
    l->texTarget = es3_functions.glGetUniformLocation(p, "uTexTarget");
    l->texMatrix = es3_functions.glGetUniformLocation(p, "uTexMatrix");
    l->texGenS = es3_functions.glGetUniformLocation(p, "uTexGenS");
    l->texGenT = es3_functions.glGetUniformLocation(p, "uTexGenT");
    l->texGenR = es3_functions.glGetUniformLocation(p, "uTexGenR");
    l->texGenQ = es3_functions.glGetUniformLocation(p, "uTexGenQ");
    l->texGenObjS = es3_functions.glGetUniformLocation(p, "uTexGenObjS");
    l->texGenObjT = es3_functions.glGetUniformLocation(p, "uTexGenObjT");
    l->texGenObjR = es3_functions.glGetUniformLocation(p, "uTexGenObjR");
    l->texGenObjQ = es3_functions.glGetUniformLocation(p, "uTexGenObjQ");
    l->texGenEyeS = es3_functions.glGetUniformLocation(p, "uTexGenEyeS");
    l->texGenEyeT = es3_functions.glGetUniformLocation(p, "uTexGenEyeT");
    l->texGenEyeR = es3_functions.glGetUniformLocation(p, "uTexGenEyeR");
    l->texGenEyeQ = es3_functions.glGetUniformLocation(p, "uTexGenEyeQ");
    l->envMode = es3_functions.glGetUniformLocation(p, "uEnvMode");
    l->envColor = es3_functions.glGetUniformLocation(p, "uEnvColor");
    l->alphaTest = es3_functions.glGetUniformLocation(p, "uAlphaTest");
    l->alphaFunc = es3_functions.glGetUniformLocation(p, "uAlphaFunc");
    l->alphaRef = es3_functions.glGetUniformLocation(p, "uAlphaRef");
    l->numClipPlanes = es3_functions.glGetUniformLocation(p, "uNumClipPlanes");
    l->clipPlanes = es3_functions.glGetUniformLocation(p, "uClipPlanes");
    for (i = 0; i < FFP_MAX_TEX; i++) {
        snprintf(name, sizeof(name), "uTex2D%d", i);
        l->tex2D[i] = es3_functions.glGetUniformLocation(p, name);
        snprintf(name, sizeof(name), "uTexCube%d", i);
        l->texCube[i] = es3_functions.glGetUniformLocation(p, name);
    }
}

static int ffp_tex_mask(ffp_context_t* c) {
    int mask = 0;
    int i;
    for (i = 0; i < FFP_MAX_TEX; i++) {
        if (c->state.tex.target[i]) mask |= (1 << i);
    }
    return mask & (FFP_TEX_MASK_COUNT - 1);
}

static char* ffp_build_fragment_source(int mask) {
    static const char version[] = "#version 300 es\n";
    size_t vlen = sizeof(version) - 1;
    const char* body = FFP_FRAGMENT_SHADER_FIXED;
    char defs[256];
    int dlen;
    size_t blen;
    char* src;
    if (strncmp(body, version, vlen) == 0) body += vlen;
    dlen = snprintf(defs, sizeof(defs),
                    "#define FFP_TEX0_CUBE %d\n"
                    "#define FFP_TEX1_CUBE %d\n"
                    "#define FFP_TEX2_CUBE %d\n"
                    "#define FFP_TEX3_CUBE %d\n",
                    (mask >> 0) & 1, (mask >> 1) & 1,
                    (mask >> 2) & 1, (mask >> 3) & 1);
    blen = strlen(body);
    src = malloc(vlen + (size_t)dlen + blen + 1);
    if (!src) return NULL;
    memcpy(src, version, vlen);
    memcpy(src + vlen, defs, (size_t)dlen);
    memcpy(src + vlen + dlen, body, blen + 1);
    return src;
}

void ffp_ensure_program(ffp_context_t* c) {
    int mask = ffp_tex_mask(c);
    if (c->program_cache[mask] != 0) {
        if (c->program != c->program_cache[mask]) {
            c->program = c->program_cache[mask];
            c->loc = c->loc_cache[mask];
        }
        c->program_failed = false;
        return;
    }
    if (c->program_failed_cache[mask]) {
        c->program = 0;
        c->program_failed = true;
        return;
    }
    char* frag_src = ffp_build_fragment_source(mask);
    GLuint vs = ffp_compile(GL_VERTEX_SHADER, FFP_VERTEX_SHADER);
    GLuint fs = ffp_compile(GL_FRAGMENT_SHADER, frag_src ? frag_src : FFP_FRAGMENT_SHADER_FIXED);
    free(frag_src);
    if (!vs || !fs) {
        if (vs) es3_functions.glDeleteShader(vs);
        if (fs) es3_functions.glDeleteShader(fs);
        c->program_failed_cache[mask] = true;
        c->program_failed = true;
        c->program = 0;
        printf("LTW-FFP: failed to build the fixed-function shader\n");
        fflush(stdout);
        return;
    }
    GLuint p = es3_functions.glCreateProgram();
    es3_functions.glAttachShader(p, vs);
    es3_functions.glAttachShader(p, fs);
    /* bind the fixed attribute locations */
    es3_functions.glBindAttribLocation(p, FFP_LOC_POSITION, "aPosition");
    es3_functions.glBindAttribLocation(p, FFP_LOC_NORMAL, "aNormal");
    es3_functions.glBindAttribLocation(p, FFP_LOC_COLOR, "aColor");
    es3_functions.glBindAttribLocation(p, FFP_LOC_SECONDARY, "aSecondaryColor");
    es3_functions.glBindAttribLocation(p, FFP_LOC_FOGCOORD, "aFogCoord");
    {
        char name[32];
        int i;
        for (i = 0; i < FFP_MAX_TEX; i++) {
            snprintf(name, sizeof(name), "aTexCoord%d", i);
            es3_functions.glBindAttribLocation(p, FFP_LOC_TEXCOORD0 + i, name);
        }
    }
    es3_functions.glLinkProgram(p);
    es3_functions.glDeleteShader(vs);
    es3_functions.glDeleteShader(fs);
    GLint status = GL_FALSE;
    es3_functions.glGetProgramiv(p, GL_LINK_STATUS, &status);
    if (status != GL_TRUE) {
        GLint len = 0;
        es3_functions.glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        if (len > 1) {
            char* log = malloc(len);
            es3_functions.glGetProgramInfoLog(p, len, NULL, log);
            FFP_TRACE("LTW-FFP: program link failed: %s\n", log);
            free(log);
        }
        es3_functions.glDeleteProgram(p);
        c->program_failed_cache[mask] = true;
        c->program_failed = true;
        c->program = 0;
        return;
    }
    c->program = p;
    c->program_failed = false;
    ffp_get_uniforms(c);
    c->program_cache[mask] = p;
    c->loc_cache[mask] = c->loc;
    c->program_failed_cache[mask] = false;
    if (ffp_trace_on()) {
        FFP_TRACE("LTW-FFP: program %u (texmask %d) linked OK\n", c->program, mask);
        FFP_TRACE("LTW-FFP:   uModelView=%d uProjection=%d uLighting=%d uTexEnabled=%d uEnvMode=%d uNumLights=%d uNormalize=%d\n",
               c->loc.modelView, c->loc.projection, c->loc.lighting, c->loc.texEnabled,
               c->loc.envMode, c->loc.numLights, c->loc.normalize);
        FFP_TRACE("LTW-FFP:   uTex2D[0]=%d uTexCube[0]=%d alphaTest=%d fogEnabled=%d\n",
               c->loc.tex2D[0], c->loc.texCube[0], c->loc.alphaTest, c->loc.fogEnabled);
    }
}

void ffp_upload_uniforms(ffp_context_t* c, uint32_t mask) {
    ffp_state_t* s = &c->state;
    ffp_uniforms_t* l = &c->loc;
    int i;
    if (mask & FFP_U_MV) {
        float normalMatrix[9];
        mat3_normal_matrix(s->modelview, normalMatrix);
        es3_functions.glUniformMatrix4fv(l->modelView, 1, GL_FALSE, s->modelview);
        es3_functions.glUniformMatrix3fv(l->normalMatrix, 1, GL_FALSE, normalMatrix);
    }
    if (mask & FFP_U_PROJ)
        es3_functions.glUniformMatrix4fv(l->projection, 1, GL_FALSE, s->projection);
    if (mask & FFP_U_NORMALIZE)
        es3_functions.glUniform1i(l->normalize, s->normalize || s->rescale_normal);
    if (mask & FFP_U_LIGHTING) {
        int enabled[FFP_MAX_LIGHTS];
        int spotlight[FFP_MAX_LIGHTS];
        for (i = 0; i < FFP_MAX_LIGHTS; i++) {
            enabled[i] = s->light.enabled[i] ? 1 : 0;
            spotlight[i] = s->light.spotlight[i] ? 1 : 0;
        }
        es3_functions.glUniform1i(l->lighting, s->lighting);
        es3_functions.glUniform1iv(l->lightEnabled, FFP_MAX_LIGHTS, enabled);
        es3_functions.glUniform1iv(l->lightSpot, FFP_MAX_LIGHTS, spotlight);
        es3_functions.glUniform4fv(l->lightPosition, FFP_MAX_LIGHTS, (float*)s->light.position);
        es3_functions.glUniform4fv(l->lightAmbient, FFP_MAX_LIGHTS, (float*)s->light.ambient);
        es3_functions.glUniform4fv(l->lightDiffuse, FFP_MAX_LIGHTS, (float*)s->light.diffuse);
        es3_functions.glUniform4fv(l->lightSpecular, FFP_MAX_LIGHTS, (float*)s->light.specular);
        es3_functions.glUniform3fv(l->lightSpotDir, FFP_MAX_LIGHTS, (float*)s->light.spot_dir);
        es3_functions.glUniform1fv(l->lightSpotCos, FFP_MAX_LIGHTS, s->light.spot_cos);
        es3_functions.glUniform1fv(l->lightSpotExp, FFP_MAX_LIGHTS, s->light.spot_exp);
        es3_functions.glUniform3fv(l->lightAtten, FFP_MAX_LIGHTS, (float*)s->light.atten);
        es3_functions.glUniform4fv(l->matAmbient, 1, s->material_front.ambient);
        es3_functions.glUniform4fv(l->matDiffuse, 1, s->material_front.diffuse);
        es3_functions.glUniform4fv(l->matSpecular, 1, s->material_front.specular);
        es3_functions.glUniform4fv(l->matEmission, 1, s->material_front.emission);
        es3_functions.glUniform1f(l->matShininess, s->material_front.shininess);
        es3_functions.glUniform4fv(l->matBackAmbient, 1, s->material_back.ambient);
        es3_functions.glUniform4fv(l->matBackDiffuse, 1, s->material_back.diffuse);
        es3_functions.glUniform4fv(l->matBackSpecular, 1, s->material_back.specular);
        es3_functions.glUniform4fv(l->matBackEmission, 1, s->material_back.emission);
        es3_functions.glUniform1f(l->matBackShininess, s->material_back.shininess);
        es3_functions.glUniform4fv(l->globalAmbient, 1, s->light.model_ambient);
        es3_functions.glUniform1i(l->localViewer, s->light.local_viewer);
        es3_functions.glUniform1i(l->twoSided, s->light.two_side);
        es3_functions.glUniform1i(l->colorMaterial, s->color_material);
        es3_functions.glUniform1i(l->colorMaterialFace, s->color_material_face);
        es3_functions.glUniform1i(l->colorMaterialMode, s->color_material_mode);
        es3_functions.glUniform1i(l->colorSum, s->color_sum);
    }
    if (mask & FFP_U_FOG) {
        es3_functions.glUniform1i(l->fogEnabled, s->fog_enabled);
        es3_functions.glUniform1i(l->fogCoordEnabled, s->fog_coord_src == GL_FOG_COORD);
        es3_functions.glUniform1i(l->fogMode, s->fog_mode);
        es3_functions.glUniform1f(l->fogStart, s->fog_start);
        es3_functions.glUniform1f(l->fogEnd, s->fog_end);
        es3_functions.glUniform1f(l->fogDensity, s->fog_density);
        es3_functions.glUniform4fv(l->fogColor, 1, s->fog_color);
    }
    if (mask & FFP_U_TEXMAT) {
        /* The texture matrix lives in s->texture, which is what glMatrixMode(GL_TEXTURE)
         * and the load/multiply entry points operate on. */
        es3_functions.glUniformMatrix4fv(l->texMatrix, FFP_MAX_TEX, GL_FALSE, (float*)s->texture);
    }
    if (mask & FFP_U_TEXENV) {
        int gen_s[FFP_MAX_TEX], gen_t[FFP_MAX_TEX], gen_r[FFP_MAX_TEX], gen_q[FFP_MAX_TEX];
        es3_functions.glUniform1iv(l->texEnabled, FFP_MAX_TEX, s->tex.enabled);
        es3_functions.glUniform1iv(l->texTarget, FFP_MAX_TEX, s->tex.target);
        for (i = 0; i < FFP_MAX_TEX; i++) {
            gen_s[i] = s->tex.gen_enabled[0][i] ? s->tex.gen_mode[0][i] : 0;
            gen_t[i] = s->tex.gen_enabled[1][i] ? s->tex.gen_mode[1][i] : 0;
            gen_r[i] = s->tex.gen_enabled[2][i] ? s->tex.gen_mode[2][i] : 0;
            gen_q[i] = s->tex.gen_enabled[3][i] ? s->tex.gen_mode[3][i] : 0;
        }
        es3_functions.glUniform1iv(l->texGenS, FFP_MAX_TEX, gen_s);
        es3_functions.glUniform1iv(l->texGenT, FFP_MAX_TEX, gen_t);
        es3_functions.glUniform1iv(l->texGenR, FFP_MAX_TEX, gen_r);
        es3_functions.glUniform1iv(l->texGenQ, FFP_MAX_TEX, gen_q);
        es3_functions.glUniform4fv(l->texGenObjS, FFP_MAX_TEX, (float*)s->tex.gen_object[0]);
        es3_functions.glUniform4fv(l->texGenObjT, FFP_MAX_TEX, (float*)s->tex.gen_object[1]);
        es3_functions.glUniform4fv(l->texGenObjR, FFP_MAX_TEX, (float*)s->tex.gen_object[2]);
        es3_functions.glUniform4fv(l->texGenObjQ, FFP_MAX_TEX, (float*)s->tex.gen_object[3]);
        es3_functions.glUniform4fv(l->texGenEyeS, FFP_MAX_TEX, (float*)s->tex.gen_eye[0]);
        es3_functions.glUniform4fv(l->texGenEyeT, FFP_MAX_TEX, (float*)s->tex.gen_eye[1]);
        es3_functions.glUniform4fv(l->texGenEyeR, FFP_MAX_TEX, (float*)s->tex.gen_eye[2]);
        es3_functions.glUniform4fv(l->texGenEyeQ, FFP_MAX_TEX, (float*)s->tex.gen_eye[3]);
        es3_functions.glUniform1iv(l->envMode, FFP_MAX_TEX, s->tex.env_mode);
        es3_functions.glUniform4fv(l->envColor, FFP_MAX_TEX, (float*)s->tex.env_color);
    }
    if (mask & FFP_U_ALPHA) {
        es3_functions.glUniform1i(l->alphaTest, s->alpha_test);
        es3_functions.glUniform1i(l->alphaFunc, s->alpha_func);
        es3_functions.glUniform1f(l->alphaRef, s->alpha_ref);
    }
    if (mask & FFP_U_CLIP) {
        /* Upload clip planes in eye space. */
        float planes[FFP_MAX_CLIP][4];
        int count = 0;
        int p;
        for (p = 0; p < FFP_MAX_CLIP; p++) {
            if (!s->clip_enabled[p]) continue;
            planes[count][0] = s->clip_plane[p][0];
            planes[count][1] = s->clip_plane[p][1];
            planes[count][2] = s->clip_plane[p][2];
            planes[count][3] = s->clip_plane[p][3];
            count++;
        }
        es3_functions.glUniform1i(l->numClipPlanes, count);
        if (count > 0) es3_functions.glUniform4fv(l->clipPlanes, count, (float*)planes);
    }
    if (mask & FFP_U_SAMPLERS) {
        es3_functions.glUniform1i(l->numLights, FFP_MAX_LIGHTS);
        /* The fragment shader declares a 2D and a cube sampler per texture unit.
         * Two different sampler types sharing a single texture unit makes every
         * draw fail with GL_INVALID_OPERATION, so the cube samplers get their own
         * half of the texture unit space. */
        for (i = 0; i < FFP_MAX_TEX; i++) {
            if (l->tex2D[i] >= 0) es3_functions.glUniform1i(l->tex2D[i], i);
            if (l->texCube[i] >= 0) es3_functions.glUniform1i(l->texCube[i], i);
        }
    }
}
