/**
 * Fixed-function pipeline emulation for the OpenGL ES wrapper.
 * Created for LTW.
 * For use under LGPL-3.0
 */

#ifndef POJAVLAUNCHER_FFP_H
#define POJAVLAUNCHER_FFP_H

#include <stdbool.h>
#include <GLES3/gl3.h>

/* Called from egl.c when the context is initialized. */
void ffp_context_init(void* context);

/* Called from egl.c when a context is destroyed. */
void ffp_context_free(void* ffp);

/* Intercepts glEnable/glDisable for fixed-function capabilities.
 * Returns true when the capability was handled and must not reach the ES driver. */
bool ffp_handle_enable(GLenum cap, GLboolean enable);

/* Intercepts glGetIntegerv for fixed-function state.
 * Returns true when the query was handled. */
bool ffp_handle_getintegerv(GLenum pname, GLint* data);

/* Intercepts glGetFloatv/glGetDoublev/glGetBooleanv for fixed-function state.
 * Returns true when the query was handled. */
bool ffp_handle_getfloatv(GLenum pname, GLfloat* data);
bool ffp_handle_getdoublev(GLenum pname, GLdouble* data);

/* Returns true when fixed-function state is actively driving the next draw. */
bool ffp_draw_active(void);

/* Intercepts glDrawElementsBaseVertex while fixed-function state is active.
 * Returns true when the draw was handled. */
bool ffp_handle_draw_elements_base_vertex(GLenum mode, GLsizei count, GLenum type, const void* indices, GLint basevertex);

#endif //POJAVLAUNCHER_FFP_H
