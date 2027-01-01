/* Windows OpenGL loader shim for BloodQuake.
 *
 * opengl32.dll only exports OpenGL 1.1. Blood's `Gl` extern service calls
 * glActiveTexture (1.3), glClientActiveTexture (1.3), glGenerateMipmap (3.0),
 * the VBO entry points glGenBuffers/glBindBuffer/glBufferData/glDeleteBuffers
 * (1.5) and the GLSL shader entry points (2.0, R15 liquid shader) directly, so
 * on Windows those symbols come from this file instead, each lazily resolved
 * through SDL_GL_GetProcAddress once a context is current.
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

/* ---- GL 2.0 shader entry points (R15 liquid shader) ----------------------
 * opengl32.dll only exports GL 1.1, so the GLSL calls used by the liquid
 * (turb) fragment shader are resolved lazily through SDL_GL_GetProcAddress
 * too. On ancient drivers without GL 2.0 the pointers stay NULL and the
 * wrappers return 0 / do nothing: liquid_shader_init sees glCreateShader()
 * == 0 and the engine falls back to the fixed-function vertex warp. */

typedef unsigned int bq_gl_uint;
typedef int bq_gl_int;
typedef int bq_gl_sizei;
typedef unsigned int bq_gl_enum;
typedef float bq_gl_float;
typedef char bq_gl_char;

typedef bq_gl_uint (*bq_gl_create_shader_fn)(bq_gl_enum);
typedef void (*bq_gl_delete_shader_fn)(bq_gl_uint);
typedef void (*bq_gl_shader_source_fn)(bq_gl_uint, bq_gl_sizei, const bq_gl_char *const *, const bq_gl_int *);
typedef void (*bq_gl_compile_shader_fn)(bq_gl_uint);
typedef void (*bq_gl_get_shader_iv_fn)(bq_gl_uint, bq_gl_enum, bq_gl_int *);
typedef void (*bq_gl_get_shader_info_log_fn)(bq_gl_uint, bq_gl_sizei, bq_gl_sizei *, bq_gl_char *);
typedef bq_gl_uint (*bq_gl_create_program_fn)(void);
typedef void (*bq_gl_delete_program_fn)(bq_gl_uint);
typedef void (*bq_gl_attach_shader_fn)(bq_gl_uint, bq_gl_uint);
typedef void (*bq_gl_link_program_fn)(bq_gl_uint);
typedef void (*bq_gl_get_program_iv_fn)(bq_gl_uint, bq_gl_enum, bq_gl_int *);
typedef void (*bq_gl_get_program_info_log_fn)(bq_gl_uint, bq_gl_sizei, bq_gl_sizei *, bq_gl_char *);
typedef void (*bq_gl_use_program_fn)(bq_gl_uint);
typedef bq_gl_int (*bq_gl_get_uniform_location_fn)(bq_gl_uint, const bq_gl_char *);
typedef void (*bq_gl_uniform_1f_fn)(bq_gl_int, bq_gl_float);
typedef void (*bq_gl_uniform_1i_fn)(bq_gl_int, bq_gl_int);
typedef void (*bq_gl_uniform_3f_fn)(bq_gl_int, bq_gl_float, bq_gl_float, bq_gl_float);

static bq_gl_create_shader_fn bq_p_glCreateShader = 0;
static bq_gl_delete_shader_fn bq_p_glDeleteShader = 0;
static bq_gl_shader_source_fn bq_p_glShaderSource = 0;
static bq_gl_compile_shader_fn bq_p_glCompileShader = 0;
static bq_gl_get_shader_iv_fn bq_p_glGetShaderiv = 0;
static bq_gl_get_shader_info_log_fn bq_p_glGetShaderInfoLog = 0;
static bq_gl_create_program_fn bq_p_glCreateProgram = 0;
static bq_gl_delete_program_fn bq_p_glDeleteProgram = 0;
static bq_gl_attach_shader_fn bq_p_glAttachShader = 0;
static bq_gl_link_program_fn bq_p_glLinkProgram = 0;
static bq_gl_get_program_iv_fn bq_p_glGetProgramiv = 0;
static bq_gl_get_program_info_log_fn bq_p_glGetProgramInfoLog = 0;
static bq_gl_use_program_fn bq_p_glUseProgram = 0;
static bq_gl_get_uniform_location_fn bq_p_glGetUniformLocation = 0;
static bq_gl_uniform_1f_fn bq_p_glUniform1f = 0;
static bq_gl_uniform_1i_fn bq_p_glUniform1i = 0;
static bq_gl_uniform_3f_fn bq_p_glUniform3f = 0;

bq_gl_uint glCreateShader(bq_gl_enum kind)
{
    if (!bq_p_glCreateShader)
        bq_p_glCreateShader = (bq_gl_create_shader_fn)SDL_GL_GetProcAddress("glCreateShader");
    return bq_p_glCreateShader ? bq_p_glCreateShader(kind) : 0;
}

void glDeleteShader(bq_gl_uint sh)
{
    if (!bq_p_glDeleteShader)
        bq_p_glDeleteShader = (bq_gl_delete_shader_fn)SDL_GL_GetProcAddress("glDeleteShader");
    if (bq_p_glDeleteShader)
        bq_p_glDeleteShader(sh);
}

void glShaderSource(bq_gl_uint sh, bq_gl_sizei count, const bq_gl_char *const *strings, const bq_gl_int *len)
{
    if (!bq_p_glShaderSource)
        bq_p_glShaderSource = (bq_gl_shader_source_fn)SDL_GL_GetProcAddress("glShaderSource");
    if (bq_p_glShaderSource)
        bq_p_glShaderSource(sh, count, strings, len);
}

void glCompileShader(bq_gl_uint sh)
{
    if (!bq_p_glCompileShader)
        bq_p_glCompileShader = (bq_gl_compile_shader_fn)SDL_GL_GetProcAddress("glCompileShader");
    if (bq_p_glCompileShader)
        bq_p_glCompileShader(sh);
}

void glGetShaderiv(bq_gl_uint sh, bq_gl_enum pname, bq_gl_int *params)
{
    if (!bq_p_glGetShaderiv)
        bq_p_glGetShaderiv = (bq_gl_get_shader_iv_fn)SDL_GL_GetProcAddress("glGetShaderiv");
    if (bq_p_glGetShaderiv)
        bq_p_glGetShaderiv(sh, pname, params);
}

void glGetShaderInfoLog(bq_gl_uint sh, bq_gl_sizei buf_size, bq_gl_sizei *len, bq_gl_char *info)
{
    if (!bq_p_glGetShaderInfoLog)
        bq_p_glGetShaderInfoLog = (bq_gl_get_shader_info_log_fn)SDL_GL_GetProcAddress("glGetShaderInfoLog");
    if (bq_p_glGetShaderInfoLog)
        bq_p_glGetShaderInfoLog(sh, buf_size, len, info);
}

bq_gl_uint glCreateProgram(void)
{
    if (!bq_p_glCreateProgram)
        bq_p_glCreateProgram = (bq_gl_create_program_fn)SDL_GL_GetProcAddress("glCreateProgram");
    return bq_p_glCreateProgram ? bq_p_glCreateProgram() : 0;
}

void glDeleteProgram(bq_gl_uint prog)
{
    if (!bq_p_glDeleteProgram)
        bq_p_glDeleteProgram = (bq_gl_delete_program_fn)SDL_GL_GetProcAddress("glDeleteProgram");
    if (bq_p_glDeleteProgram)
        bq_p_glDeleteProgram(prog);
}

void glAttachShader(bq_gl_uint prog, bq_gl_uint sh)
{
    if (!bq_p_glAttachShader)
        bq_p_glAttachShader = (bq_gl_attach_shader_fn)SDL_GL_GetProcAddress("glAttachShader");
    if (bq_p_glAttachShader)
        bq_p_glAttachShader(prog, sh);
}

void glLinkProgram(bq_gl_uint prog)
{
    if (!bq_p_glLinkProgram)
        bq_p_glLinkProgram = (bq_gl_link_program_fn)SDL_GL_GetProcAddress("glLinkProgram");
    if (bq_p_glLinkProgram)
        bq_p_glLinkProgram(prog);
}

void glGetProgramiv(bq_gl_uint prog, bq_gl_enum pname, bq_gl_int *params)
{
    if (!bq_p_glGetProgramiv)
        bq_p_glGetProgramiv = (bq_gl_get_program_iv_fn)SDL_GL_GetProcAddress("glGetProgramiv");
    if (bq_p_glGetProgramiv)
        bq_p_glGetProgramiv(prog, pname, params);
}

void glGetProgramInfoLog(bq_gl_uint prog, bq_gl_sizei buf_size, bq_gl_sizei *len, bq_gl_char *info)
{
    if (!bq_p_glGetProgramInfoLog)
        bq_p_glGetProgramInfoLog = (bq_gl_get_program_info_log_fn)SDL_GL_GetProcAddress("glGetProgramInfoLog");
    if (bq_p_glGetProgramInfoLog)
        bq_p_glGetProgramInfoLog(prog, buf_size, len, info);
}

void glUseProgram(bq_gl_uint prog)
{
    if (!bq_p_glUseProgram)
        bq_p_glUseProgram = (bq_gl_use_program_fn)SDL_GL_GetProcAddress("glUseProgram");
    if (bq_p_glUseProgram)
        bq_p_glUseProgram(prog);
}

bq_gl_int glGetUniformLocation(bq_gl_uint prog, const bq_gl_char *name)
{
    if (!bq_p_glGetUniformLocation)
        bq_p_glGetUniformLocation = (bq_gl_get_uniform_location_fn)SDL_GL_GetProcAddress("glGetUniformLocation");
    return bq_p_glGetUniformLocation ? bq_p_glGetUniformLocation(prog, name) : -1;
}

void glUniform1f(bq_gl_int location, bq_gl_float v0)
{
    if (!bq_p_glUniform1f)
        bq_p_glUniform1f = (bq_gl_uniform_1f_fn)SDL_GL_GetProcAddress("glUniform1f");
    if (bq_p_glUniform1f)
        bq_p_glUniform1f(location, v0);
}

void glUniform1i(bq_gl_int location, bq_gl_int v0)
{
    if (!bq_p_glUniform1i)
        bq_p_glUniform1i = (bq_gl_uniform_1i_fn)SDL_GL_GetProcAddress("glUniform1i");
    if (bq_p_glUniform1i)
        bq_p_glUniform1i(location, v0);
}

void glUniform3f(bq_gl_int location, bq_gl_float v0, bq_gl_float v1, bq_gl_float v2)
{
    if (!bq_p_glUniform3f)
        bq_p_glUniform3f = (bq_gl_uniform_3f_fn)SDL_GL_GetProcAddress("glUniform3f");
    if (bq_p_glUniform3f)
        bq_p_glUniform3f(location, v0, v1, v2);
}

#endif /* _WIN32 */
