_Static_assert(sizeof(Shader) == 16 && _Alignof(Shader) == 8 && offsetof(Shader, id) == 0 &&
               offsetof(Shader, locs) == 8, "check NativeShader");
_Static_assert(BLEND_ALPHA == 0 && BLEND_ADDITIVE == 1 && BLEND_MULTIPLIED == 2 && BLEND_ADD_COLORS == 3 &&
               BLEND_SUBTRACT_COLORS == 4 && BLEND_ALPHA_PREMULTIPLY == 5, "check blend modes");
_Static_assert(SHADER_UNIFORM_FLOAT == 0 && SHADER_UNIFORM_VEC4 == 3 && SHADER_UNIFORM_INT == 4 &&
               SHADER_UNIFORM_IVEC4 == 7 && SHADER_UNIFORM_UINT == 8 && SHADER_UNIFORM_UIVEC4 == 11 &&
               SHADER_UNIFORM_SAMPLER2D == 12, "check uniform types");

typedef struct { int location, type, count, automatic; } RlbUniform;
typedef struct { int unit, previous; } RlbSampler;
enum { SH_OK, SH_VERTEX, SH_FRAGMENT, SH_LINK, SH_ALLOCATION, SH_UNSUPPORTED, SH_MISSING,
       SH_INACTIVE, SH_NO_UNITS, SH_DEVICE, SH_BAD_TYPE };

bool rlb_shaders_supported(void)
{
#if defined(PLATFORM_MEMORY)
    return false;
#else
    return true;
#endif
}

bool rlb_supports_opengl_43(void)
{
#if defined(PLATFORM_MEMORY)
    return false;
#else
    return GLAD_GL_VERSION_4_3 != 0;
#endif
}

int rlb_shader_open(const char *vertex, const char *fragment, Shader *out)
{
    if (!rlb_shaders_supported()) return SH_UNSUPPORTED;
    failed_stage = 0;
    Shader program = LoadShaderFromMemory(*vertex ? vertex : NULL, *fragment ? fragment : NULL);
    // A link failure returns the context-owned default shader, which passes IsShaderValid.
    if (program.id == rlGetShaderIdDefault()) return SH_LINK;
    if (!IsShaderValid(program)) {
        UnloadShader(program);
        return failed_stage ? failed_stage : SH_ALLOCATION;
    }
    *out = program;
    return SH_OK;
}

void rlb_shader_close(const Shader *shader)
{
    rlDrawRenderBatchActive();
    rlDisableShader();
    UnloadShader(*shader);
}

void rlb_shader_begin(const Shader *shader, Shader *previous)
{
#if !defined(PLATFORM_MEMORY)
    *previous = (Shader){ RLGL.State.currentShaderId, RLGL.State.currentShaderLocs };
    BeginShaderMode(*shader);
#endif
}

void rlb_shader_end(const Shader *previous)
{
    if (previous->id == rlGetShaderIdDefault()) EndShaderMode();
    else BeginShaderMode(*previous);
}

int rlb_shader_attribute(const Shader *shader, const char *name)
{
    return GetShaderLocationAttrib(*shader, name);
}

#if !defined(PLATFORM_MEMORY)
static int uniform_kind(GLint type)
{
    static const GLint types[] = {
        GL_FLOAT, GL_FLOAT_VEC2, GL_FLOAT_VEC3, GL_FLOAT_VEC4,
        GL_INT, GL_INT_VEC2, GL_INT_VEC3, GL_INT_VEC4,
        GL_UNSIGNED_INT, GL_UNSIGNED_INT_VEC2, GL_UNSIGNED_INT_VEC3, GL_UNSIGNED_INT_VEC4,
        GL_SAMPLER_2D, GL_FLOAT_MAT4, GL_BOOL, GL_BOOL_VEC2, GL_BOOL_VEC3, GL_BOOL_VEC4
    };
    int kind = -1;
    for (int i = 0; i < (int)(sizeof(types)/sizeof(types[0])); i++) {
        if (type == types[i]) kind = i;
    }
    return kind;
}
#endif

int rlb_shader_uniform(const Shader *shader, const char *name, RlbUniform *out)
{
#if defined(PLATFORM_MEMORY)
    return SH_UNSUPPORTED;
#else
    int loc = GetShaderLocation(*shader, name);
    if (loc < 0) return SH_MISSING;
    GLuint index = GL_INVALID_INDEX;
    glGetUniformIndices(shader->id, 1, &name, &index);
    if (index == GL_INVALID_INDEX) return SH_MISSING;
    GLint type = 0, size = 0;
    glGetActiveUniformsiv(shader->id, 1, &index, GL_UNIFORM_TYPE, &type);
    glGetActiveUniformsiv(shader->id, 1, &index, GL_UNIFORM_SIZE, &size);
    if (size <= 0) return SH_DEVICE;
    int kind = uniform_kind(type);
    if (kind == -1) return SH_BAD_TYPE;
    const int reserved[] = { SHADER_LOC_MATRIX_MVP, SHADER_LOC_MATRIX_VIEW, SHADER_LOC_MATRIX_PROJECTION,
        SHADER_LOC_MATRIX_MODEL, SHADER_LOC_MATRIX_NORMAL, SHADER_LOC_COLOR_DIFFUSE, SHADER_LOC_MAP_DIFFUSE };
    int automatic = 0;
    for (size_t i = 0; shader->locs && i < sizeof(reserved)/sizeof(reserved[0]); i++) {
        if (loc == shader->locs[reserved[i]]) automatic = 1;
    }
    *out = (RlbUniform){ loc, kind, size, automatic };
    return SH_OK;
#endif
}

static unsigned before_uniform(const Shader *shader)
{
#if !defined(PLATFORM_MEMORY)
    if (!shader->locs) {
        // SetShaderValue leaves the compute program active, outside rlgl's drawing state.
        GLint previous = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
        return (unsigned)previous;
    }
    // rlgl evaluates uniforms at submission, not when a sprite is queued.
    if (shader->id == RLGL.State.currentShaderId && RLGL.State.vertexCounter) rlDrawRenderBatchActive();
#endif
    return 0;
}

static void upload_uniform(const Shader *shader, const RlbUniform *uniform, const void *values, int count)
{
    int kind = uniform->type;
    if (kind >= 14) kind = SHADER_UNIFORM_INT + (kind - 14);
    unsigned previous = before_uniform(shader);
    if (count == 1) SetShaderValue(*shader, uniform->location, values, kind);
    else SetShaderValueV(*shader, uniform->location, values, kind, count);
    if (!shader->locs) rlEnableShader(previous);
}

void rlb_shader_floats(const Shader *shader, const RlbUniform *uniform, const float *values, int count)
{
    upload_uniform(shader, uniform, values, count);
}

void rlb_shader_ints(const Shader *shader, const RlbUniform *uniform, const int *values, int count)
{
    upload_uniform(shader, uniform, values, count);
}

void rlb_shader_uints(const Shader *shader, const RlbUniform *uniform, const unsigned *values, int count)
{
    upload_uniform(shader, uniform, values, count);
}

void rlb_shader_matrix(const Shader *shader, const RlbUniform *uniform, const Matrix *matrix)
{
    unsigned previous = before_uniform(shader);
    SetShaderValueMatrix(*shader, uniform->location, *matrix);
    if (!shader->locs) rlEnableShader(previous);
}

int rlb_sampler_begin(const Shader *shader, const RlbUniform *uniform, const Texture *texture, RlbSampler *saved)
{
#if defined(PLATFORM_MEMORY)
    return SH_UNSUPPORTED;
#else
    if (shader->id != RLGL.State.currentShaderId) return SH_INACTIVE;
    unsigned *slots = RLGL.State.activeTextureId;
    int freeSlot = -1;
    bool bound = false;
    for (int i = 0; i < RL_DEFAULT_BATCH_MAX_TEXTURE_UNITS; i++) {
        if (slots[i] == texture->id) bound = true;
        if (!slots[i] && freeSlot == -1) freeSlot = i;
    }
    if (!bound && freeSlot < 0) return SH_NO_UNITS;
    before_uniform(shader);
    glGetUniformiv(shader->id, uniform->location, &saved->previous);
    saved->unit = bound ? 0 : freeSlot + 1;
    rlb_keep_samplers = true;
    SetShaderValueTexture(*shader, uniform->location, *texture);
    return SH_OK;
#endif
}

void rlb_sampler_end(const Shader *shader, const RlbUniform *uniform, const RlbSampler *saved)
{
#if !defined(PLATFORM_MEMORY)
    before_uniform(shader);
    SetShaderValue(*shader, uniform->location, &saved->previous, SHADER_UNIFORM_SAMPLER2D);
    if (!saved->unit) return;
    RLGL.State.activeTextureId[saved->unit - 1] = 0;
    glActiveTexture(GL_TEXTURE0 + saved->unit);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    if (saved->unit == 1) rlb_keep_samplers = false;
#endif
}

#if defined(PLATFORM_MEMORY)
// rlSetBlendMode is empty on RLSW. It has blend factors but no subtraction equation.
static int software_mode;
static sw_blend_f software_factors;

static void software_blend(float *dst, const float *src)
{
    if (software_mode == BLEND_SUBTRACT_COLORS) {
        for (int i = 0; i < 4; i++) dst[i] = src[i] > dst[i] ? src[i] - dst[i] : 0;
    } else {
        software_factors(dst, src);
        // RLSW's scalar and NEON pixel stores do not saturate above one.
        for (int i = 0; i < 4; i++) if (dst[i] > 1.0f) dst[i] = 1.0f;
    }
}
#endif

int rlb_blend_mode(int mode)
{
#if defined(PLATFORM_MEMORY)
    int previous = software_mode;
    software_mode = mode;
    switch (mode) {
        case BLEND_ALPHA: glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); break;
        case BLEND_ADDITIVE: glBlendFunc(GL_SRC_ALPHA, GL_ONE); break;
        case BLEND_MULTIPLIED: glBlendFunc(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA); break;
        case BLEND_ADD_COLORS:
        case BLEND_SUBTRACT_COLORS: glBlendFunc(GL_ONE, GL_ONE); break;
        case BLEND_ALPHA_PREMULTIPLY: glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); break;
    }
    if (mode != BLEND_ALPHA) {
        // Opaque source pixels still depend on the destination in these modes.
        RLSW.blendFlags = 0;
        software_factors = RLSW.blendFunc;
        RLSW.blendFunc = software_blend;
    }
#else
    int previous = RLGL.State.currentBlendMode;
    if (mode == BLEND_ALPHA) EndBlendMode();
    else BeginBlendMode(mode);
#endif
    return previous;
}

Shader rlb_mesh_shader(void)
{
#if defined(PLATFORM_MEMORY)
    return (Shader){0};
#else
    // DrawMesh bypasses batch submission, including its extra sampler bindings.
    for (int i = 0; i < RL_DEFAULT_BATCH_MAX_TEXTURE_UNITS; i++) {
        if (RLGL.State.activeTextureId[i]) {
            rlActiveTextureSlot(i + 1);
            rlEnableTexture(RLGL.State.activeTextureId[i]);
        }
    }
    rlActiveTextureSlot(0);
    return (Shader){ RLGL.State.currentShaderId, RLGL.State.currentShaderLocs };
#endif
}

#if !defined(PLATFORM_MEMORY)
static bool valid_instance_attribute(Shader shader)
{
    if (shader.locs[SHADER_LOC_VERTEX_INSTANCETRANSFORM] != RL_DEFAULT_SHADER_ATTRIB_LOCATION_INSTANCETRANSFORM) return false;
    GLint count = 0;
    glGetProgramiv(shader.id, GL_ACTIVE_ATTRIBUTES, &count);
    for (int i = 0; i < count; i++) {
        char name[32];
        GLsizei length;
        GLint size;
        GLenum type;
        glGetActiveAttrib(shader.id, i, sizeof(name), &length, &size, &type, name);
        if (strcmp(name, RL_DEFAULT_SHADER_ATTRIB_NAME_INSTANCETRANSFORM) == 0) return type == GL_FLOAT_MAT4 && size == 1;
    }
    return false;
}
#endif

int rlb_material_prepare(Material *material, int *previous, bool *instanced)
{
#if defined(PLATFORM_MEMORY)
    for (int i = 1; i <= MATERIAL_MAP_BRDF; i++) if (material->maps[i].texture.id) return MAT_MAP;
#else
    Shader shader = material->shader;
    *instanced = shader.locs[SHADER_LOC_VERTEX_INSTANCETRANSFORM] != -1;
    if (*instanced && !valid_instance_attribute(shader)) return MAT_SHADER;
    const char *names[] = { "texture0", "texture1", "texture2", "texture3", "texture4", "texture5",
                            "texture6", "texture7", "texture8", "texture9", "texture10" };
    for (int i = 1; i <= MATERIAL_MAP_BRDF; i++) {
        if (!material->maps[i].texture.id) continue;
        if (i <= RL_DEFAULT_BATCH_MAX_TEXTURE_UNITS && RLGL.State.activeTextureId[i - 1] &&
            RLGL.State.currentShaderId == shader.id) return MAT_CONFLICT;
        GLuint index = GL_INVALID_INDEX;
        glGetUniformIndices(shader.id, 1, &names[i], &index);
        if (index == GL_INVALID_INDEX) return MAT_MAP;
        GLint type = 0, size = 0;
        glGetActiveUniformsiv(shader.id, 1, &index, GL_UNIFORM_TYPE, &type);
        glGetActiveUniformsiv(shader.id, 1, &index, GL_UNIFORM_SIZE, &size);
        bool cube = i >= MATERIAL_MAP_CUBEMAP && i <= MATERIAL_MAP_PREFILTER;
        if (size != 1 || type != (cube ? GL_SAMPLER_CUBE : GL_SAMPLER_2D)) return MAT_MAP;
        int loc = glGetUniformLocation(shader.id, names[i]);
        if (loc < 0) return MAT_MAP;
        shader.locs[SHADER_LOC_MAP_DIFFUSE + i] = loc;
        glGetUniformiv(shader.id, loc, previous + i);
        // with_sampler can bind texture5 (or any named sampler) to a different, lower unit.
        int unit = previous[i];
        if (RLGL.State.currentShaderId == shader.id && unit > 0 && unit <= RL_DEFAULT_BATCH_MAX_TEXTURE_UNITS &&
            RLGL.State.activeTextureId[unit - 1]) return MAT_CONFLICT;
    }
#endif
    return 0;
}

void rlb_material_restore(const Material *material, const int *previous)
{
#if !defined(PLATFORM_MEMORY)
    bool changed = false;
    for (int i = 1; i <= MATERIAL_MAP_BRDF; i++) {
        if (!material->maps[i].texture.id) continue;
        if (!changed) rlEnableShader(material->shader.id);
        changed = true;
        glUniform1i(material->shader.locs[SHADER_LOC_MAP_DIFFUSE + i], previous[i]);
        if (i <= RL_DEFAULT_BATCH_MAX_TEXTURE_UNITS && RLGL.State.activeTextureId[i - 1]) {
            rlActiveTextureSlot(i);
            rlEnableTexture(RLGL.State.activeTextureId[i - 1]);
        }
    }
    if (changed) rlDisableShader();
    rlActiveTextureSlot(0);
#endif
}
