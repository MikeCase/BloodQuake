/* Windows OpenGL loader shim for BloodQuake.
 *
 * opengl32.dll only exports OpenGL 1.1. Blood's `Gl` extern service calls
 * glActiveTexture (1.3), glClientActiveTexture (1.3), glGenerateMipmap (3.0)
 * and the VBO entry points glGenBuffers/glBindBuffer/glBufferData/glDeleteBuffers
 * (1.5) directly, so on Windows those symbols come from this file instead, each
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

typedef void (*bq_gl_gen_buffers_fn)(int, unsigned int *);
typedef void (*bq_gl_bind_buffer_fn)(unsigned int, unsigned int);
typedef void (*bq_gl_buffer_data_fn)(unsigned int, long long, const void *, unsigned int);
typedef void (*bq_gl_delete_buffers_fn)(int, const unsigned int *);

static bq_gl_gen_buffers_fn bq_p_glGenBuffers = 0;
static bq_gl_bind_buffer_fn bq_p_glBindBuffer = 0;
static bq_gl_buffer_data_fn bq_p_glBufferData = 0;
static bq_gl_delete_buffers_fn bq_p_glDeleteBuffers = 0;

void glGenBuffers(int n, unsigned int *ids)
{
    if (!bq_p_glGenBuffers) {
        bq_p_glGenBuffers = (bq_gl_gen_buffers_fn)SDL_GL_GetProcAddress("glGenBuffers");
    }
    if (bq_p_glGenBuffers)
        bq_p_glGenBuffers(n, ids);
}

void glBindBuffer(unsigned int target, unsigned int id)
{
    if (!bq_p_glBindBuffer) {
        bq_p_glBindBuffer = (bq_gl_bind_buffer_fn)SDL_GL_GetProcAddress("glBindBuffer");
    }
    if (bq_p_glBindBuffer)
        bq_p_glBindBuffer(target, id);
}

void glBufferData(unsigned int target, long long size, const void *data, unsigned int usage)
{
    if (!bq_p_glBufferData) {
        bq_p_glBufferData = (bq_gl_buffer_data_fn)SDL_GL_GetProcAddress("glBufferData");
    }
    if (bq_p_glBufferData)
        bq_p_glBufferData(target, size, data, usage);
}

void glDeleteBuffers(int n, const unsigned int *ids)
{
    if (!bq_p_glDeleteBuffers) {
        bq_p_glDeleteBuffers = (bq_gl_delete_buffers_fn)SDL_GL_GetProcAddress("glDeleteBuffers");
    }
    if (bq_p_glDeleteBuffers)
        bq_p_glDeleteBuffers(n, ids);
}

#endif /* _WIN32 */
