/* Windows OpenGL loader shim for BloodQuake.
 *
 * opengl32.dll only exports OpenGL 1.1. Blood's `Gl` extern service calls
 * glActiveTexture (1.3), glClientActiveTexture (1.3) and glGenerateMipmap (3.0)
 * directly, so on Windows those three symbols come from this file instead, each
 * lazily resolved through SDL_GL_GetProcAddress once a context is current.
 *
 * No SDL/GL headers are included on purpose: the build needs no include dirs,
 * just SDL2.lib (import library) + opengl32.lib. On Linux this file is not
 * compiled (.package `windows:` link only) and libGL exports the symbols itself.
 */
#if defined(_WIN32)

extern void *SDL_GL_GetProcAddress(const char *proc);

typedef void (*bq_gl_active_texture_fn)(unsigned int);
typedef void (*bq_gl_generate_mipmap_fn)(unsigned int);

static bq_gl_active_texture_fn bq_p_glActiveTexture = 0;
static bq_gl_active_texture_fn bq_p_glClientActiveTexture = 0;
static bq_gl_generate_mipmap_fn bq_p_glGenerateMipmap = 0;

void glActiveTexture(unsigned int texture)
{
    if (!bq_p_glActiveTexture) {
        bq_p_glActiveTexture =
            (bq_gl_active_texture_fn)SDL_GL_GetProcAddress("glActiveTexture");
    }
    if (bq_p_glActiveTexture)
        bq_p_glActiveTexture(texture);
}

void glClientActiveTexture(unsigned int texture)
{
    if (!bq_p_glClientActiveTexture) {
        bq_p_glClientActiveTexture =
            (bq_gl_active_texture_fn)SDL_GL_GetProcAddress("glClientActiveTexture");
    }
    if (bq_p_glClientActiveTexture)
        bq_p_glClientActiveTexture(texture);
}

void glGenerateMipmap(unsigned int target)
{
    if (!bq_p_glGenerateMipmap) {
        bq_p_glGenerateMipmap =
            (bq_gl_generate_mipmap_fn)SDL_GL_GetProcAddress("glGenerateMipmap");
    }
    if (bq_p_glGenerateMipmap)
        bq_p_glGenerateMipmap(target);
}

#endif /* _WIN32 */
