enum { COMPUTE_COMPILE = 4, COMPUTE_LINK, COMPUTE_LAYOUT, COMPUTE_SIZE };
typedef struct {
    unsigned storage_bindings, storage_blocks, image_units, image_uniforms;
    uint64_t storage_block_bytes;
    unsigned group_counts[3];
} RlbComputeLimits;
typedef struct { unsigned slot, minimum, buffer; Texture image; unsigned read_only; } RlbBinding;
typedef struct { unsigned id, bytes; } RlbStorage;
_Static_assert(sizeof(RlbComputeLimits) == 40 && offsetof(RlbComputeLimits, group_counts) == 24 &&
               sizeof(RlbBinding) == 36 && offsetof(RlbBinding, image) == 12 && sizeof(RlbStorage) == 8,
               "check Compute.Limits, NativeBinding and NativeStorage");

bool rlb_compute_supported(void)
{
#if defined(GRAPHICS_API_OPENGL_43)
    return rlb_supports_opengl_43() && glDispatchCompute && glMemoryBarrier && glBindImageTexture &&
        glGetProgramInterfaceiv && glGetProgramResourceiv && glClearBufferData;
#else
    return false;
#endif
}

int rlb_compute_limits(RlbComputeLimits *out)
{
#if defined(GRAPHICS_API_OPENGL_43)
    if (!rlb_compute_supported()) return TEX_UNSUPPORTED;
    rlb_texture_status();
    GLint bindings = 0, blocks = 0, units = 0, images = 0, groups[3] = { 0 };
    GLint64 bytes = 0;
    glGetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS, &bindings);
    glGetIntegerv(GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS, &blocks);
    glGetIntegerv(GL_MAX_IMAGE_UNITS, &units);
    glGetIntegerv(GL_MAX_COMPUTE_IMAGE_UNIFORMS, &images);
    glGetInteger64v(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &bytes);
    for (unsigned i = 0; i < 3; i++) glGetIntegeri_v(GL_MAX_COMPUTE_WORK_GROUP_COUNT, i, groups + i);
    int status = rlb_texture_status();
    if (status) return status;
    if (bindings < 1 || blocks < 1 || units < 1 || images < 1 || bytes < 1 ||
        groups[0] < 1 || groups[1] < 1 || groups[2] < 1) return TEX_DEVICE;
    *out = (RlbComputeLimits){ bindings, blocks, units, images, bytes, { groups[0], groups[1], groups[2] } };
    return TEX_OK;
#else
    return TEX_UNSUPPORTED;
#endif
}

int rlb_compute_link(const char *source, Shader *out, unsigned *capacity)
{
#if defined(GRAPHICS_API_OPENGL_43)
    if (!rlb_compute_supported()) return TEX_UNSUPPORTED;
    rlb_texture_status();
    unsigned stage = rlLoadShader(source, RL_COMPUTE_SHADER);
    if (!stage) return rlb_texture_status() == TEX_ALLOCATION ? TEX_ALLOCATION : COMPUTE_COMPILE;
    unsigned id = rlLoadShaderProgramCompute(stage);
    if (id) glDetachShader(id, stage);
    rlUnloadShader(stage);
    if (!id) return rlb_texture_status() == TEX_ALLOCATION ? TEX_ALLOCATION : COMPUTE_LINK;
    GLint blocks = 0, uniforms = 0;
    glGetProgramInterfaceiv(id, GL_SHADER_STORAGE_BLOCK, GL_ACTIVE_RESOURCES, &blocks);
    glGetProgramInterfaceiv(id, GL_UNIFORM, GL_ACTIVE_RESOURCES, &uniforms);
    int status = rlb_texture_status();
    if (status || blocks < 0 || uniforms < 0) {
        rlUnloadShaderProgram(id);
        return status ? status : TEX_DEVICE;
    }
    *capacity = (unsigned)blocks + (unsigned)uniforms;
    *out = (Shader){ .id = id };
    return TEX_OK;
#else
    return TEX_UNSUPPORTED;
#endif
}

#if defined(GRAPHICS_API_OPENGL_43)
static void compute_require(RlbBinding *bindings, unsigned *length, unsigned slot, unsigned minimum)
{
    for (unsigned i = 0; i < *length; i++) {
        if (bindings[i].slot == slot && (bindings[i].minimum == 0) == (minimum == 0)) {
            if (bindings[i].minimum < minimum) bindings[i].minimum = minimum;
            return;
        }
    }
    bindings[(*length)++] = (RlbBinding){ .slot = slot, .minimum = minimum };
}
#endif

int rlb_compute_layout(unsigned id, const RlbComputeLimits *limits, RlbBinding *bindings, size_t capacity, unsigned *length)
{
#if defined(GRAPHICS_API_OPENGL_43)
    GLint count = 0, blocks = 0, uniforms = 0;
    glGetProgramiv(id, GL_ACTIVE_UNIFORM_BLOCKS, &count);
    if (count) return COMPUTE_LAYOUT;
    glGetProgramiv(id, GL_ACTIVE_ATOMIC_COUNTER_BUFFERS, &count);
    if (count) return COMPUTE_LAYOUT;
    glGetProgramInterfaceiv(id, GL_SHADER_STORAGE_BLOCK, GL_ACTIVE_RESOURCES, &blocks);
    glGetProgramInterfaceiv(id, GL_UNIFORM, GL_ACTIVE_RESOURCES, &uniforms);
    if (blocks < 0 || uniforms < 0 || (size_t)blocks + uniforms > capacity) return TEX_DEVICE;
    if ((unsigned)blocks > limits->storage_blocks) return COMPUTE_LAYOUT;
    *length = 0;
    for (int i = 0; i < blocks; i++) {
        const GLenum properties[] = { GL_BUFFER_BINDING, GL_BUFFER_DATA_SIZE };
        GLint block[2] = { -1, -1 };
        glGetProgramResourceiv(id, GL_SHADER_STORAGE_BLOCK, i, 2, properties, 2, NULL, block);
        if ((unsigned)block[0] >= limits->storage_bindings || block[1] < 0) return COMPUTE_LAYOUT;
        compute_require(bindings, length, block[0], block[1] ? (unsigned)block[1] : 1);
    }
    unsigned images = 0;
    for (int i = 0; i < uniforms; i++) {
        const GLenum properties[] = { GL_TYPE, GL_ARRAY_SIZE, GL_LOCATION };
        GLint uniform[3] = { 0, 0, -1 }, slot = -1;
        glGetProgramResourceiv(id, GL_UNIFORM, i, 3, properties, 3, NULL, uniform);
        if (uniform[2] < 0 || uniform[1] < 1) return COMPUTE_LAYOUT;
        if (uniform[0] != GL_IMAGE_2D) {
            if (uniform_kind(uniform[0]) < 0 || uniform[0] == GL_SAMPLER_2D) return COMPUTE_LAYOUT;
            continue;
        }
        if (uniform[1] != 1 || ++images > limits->image_uniforms) return COMPUTE_LAYOUT;
        glGetUniformiv(id, uniform[2], &slot);
        if ((unsigned)slot >= limits->image_units) return COMPUTE_LAYOUT;
        compute_require(bindings, length, slot, 0);
    }
    return rlb_texture_status();
#else
    return TEX_UNSUPPORTED;
#endif
}

int rlb_compute_texture(int width, int height, int format, const unsigned char *data, size_t length, Texture *out)
{
#if defined(GRAPHICS_API_OPENGL_43)
    if (!data || !length || length != (size_t)GetPixelDataSize(width, height, format)) return TEX_DEVICE;
    rlDrawRenderBatchActive();
    rlb_texture_status();
    GLint previous = 0, alignment = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    unsigned id = rlLoadTexture(data, width, height, format, 1);
    glBindTexture(GL_TEXTURE_2D, previous);
    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    int status = rlb_texture_status();
    if (status || !id) {
        if (id) rlUnloadTexture(id);
        return status ? status : TEX_ALLOCATION;
    }
    *out = (Texture){ id, width, height, 1, format };
    return TEX_OK;
#else
    return TEX_UNSUPPORTED;
#endif
}

void rlb_compute_close(unsigned id)
{
#if defined(GRAPHICS_API_OPENGL_43)
    rlUnloadShaderProgram(id);
#endif
}

int rlb_storage_open(unsigned bytes, const unsigned char *data, size_t length, RlbStorage *out)
{
#if defined(GRAPHICS_API_OPENGL_43)
    if (!rlb_compute_supported()) return TEX_UNSUPPORTED;
    rlb_texture_status();
    GLint64 limit = 0;
    glGetInteger64v(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &limit);
    if (!bytes || bytes > limit || (length && bytes != length)) return COMPUTE_SIZE;
    GLint previous = 0;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_BINDING, &previous);
    unsigned id = rlLoadShaderBuffer(bytes, length ? data : NULL, RL_DYNAMIC_COPY);
    unsigned actual = id ? rlGetShaderBufferSize(id) : 0;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, previous);
    int status = rlb_texture_status();
    if (status || actual != bytes) {
        if (id) rlUnloadShaderBuffer(id);
        return status ? status : TEX_ALLOCATION;
    }
    *out = (RlbStorage){ id, actual };
    return TEX_OK;
#else
    return TEX_UNSUPPORTED;
#endif
}

void rlb_storage_close(unsigned id)
{
#if defined(GRAPHICS_API_OPENGL_43)
    rlUnloadShaderBuffer(id);
#endif
}

int rlb_storage_update(RlbStorage *buffer, unsigned offset, const unsigned char *data, size_t length)
{
#if defined(GRAPHICS_API_OPENGL_43)
    rlb_texture_status();
    GLint previous = 0;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_BINDING, &previous);
    rlUpdateShaderBuffer(buffer->id, data, (unsigned)length, offset);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, previous);
    return rlb_texture_status();
#else
    return TEX_UNSUPPORTED;
#endif
}

int rlb_storage_read(const RlbStorage *buffer, unsigned offset, unsigned char *out, size_t length)
{
#if defined(GRAPHICS_API_OPENGL_43)
    rlb_texture_status();
    GLint previous = 0;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_BINDING, &previous);
    rlReadShaderBuffer(buffer->id, out, (unsigned)length, offset);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, previous);
    return rlb_texture_status();
#else
    return TEX_UNSUPPORTED;
#endif
}

int rlb_storage_copy(RlbStorage *dest, unsigned offset, const RlbStorage *source, unsigned start, unsigned bytes)
{
#if defined(GRAPHICS_API_OPENGL_43)
    rlb_texture_status();
    GLint reader = 0, writer = 0;
    glGetIntegerv(GL_COPY_READ_BUFFER_BINDING, &reader);
    glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &writer);
    rlCopyShaderBuffer(dest->id, source->id, offset, start, bytes);
    glBindBuffer(GL_COPY_READ_BUFFER, reader);
    glBindBuffer(GL_COPY_WRITE_BUFFER, writer);
    return rlb_texture_status();
#else
    return TEX_UNSUPPORTED;
#endif
}

#if defined(GRAPHICS_API_OPENGL_43)
typedef struct { GLint storage, texture, level, layered, layer, access, format; GLint64 start, size; } RlbPrevious;

static void compute_bind(const RlbBinding *binding, RlbPrevious *p)
{
    unsigned i = binding->slot;
    if (binding->buffer) {
        glGetIntegeri_v(GL_SHADER_STORAGE_BUFFER_BINDING, i, &p->storage);
        if (p->storage) {
            glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_START, i, &p->start);
            glGetInteger64i_v(GL_SHADER_STORAGE_BUFFER_SIZE, i, &p->size);
        }
        rlBindShaderBuffer(binding->buffer, i);
    } else {
        glGetIntegeri_v(GL_IMAGE_BINDING_NAME, i, &p->texture);
        glGetIntegeri_v(GL_IMAGE_BINDING_LEVEL, i, &p->level);
        glGetIntegeri_v(GL_IMAGE_BINDING_LAYERED, i, &p->layered);
        glGetIntegeri_v(GL_IMAGE_BINDING_LAYER, i, &p->layer);
        glGetIntegeri_v(GL_IMAGE_BINDING_ACCESS, i, &p->access);
        glGetIntegeri_v(GL_IMAGE_BINDING_FORMAT, i, &p->format);
        rlBindImageTexture(binding->image.id, i, binding->image.format, binding->read_only);
    }
}

static void compute_restore(const RlbBinding *binding, const RlbPrevious *p)
{
    unsigned i = binding->slot;
    if (binding->buffer) {
        if (p->size > 0) glBindBufferRange(GL_SHADER_STORAGE_BUFFER, i, p->storage, p->start, p->size);
        else rlBindShaderBuffer(p->storage, i);
    } else {
        glBindImageTexture(i, p->texture, p->level, p->layered, p->layer, p->access, p->format);
    }
}

static void compute_mipmaps(const RlbBinding *bindings, size_t length)
{
    GLint previous = -1;
    for (size_t i = 0; i < length; i++) {
        if (bindings[i].read_only || bindings[i].image.mipmaps <= 1) continue;
        if (previous == -1) glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
        Texture updated = bindings[i].image;
        GenTextureMipmaps(&updated);
    }
    if (previous != -1) glBindTexture(GL_TEXTURE_2D, previous);
}
#endif

int rlb_dispatch_bound(unsigned id, const RlbBinding *bindings, size_t length, unsigned x, unsigned y, unsigned z)
{
#if defined(GRAPHICS_API_OPENGL_43)
    RlbPrevious local[8] = { 0 };
    RlbPrevious *previous = length <= sizeof(local)/sizeof(*local) ? local : calloc(length, sizeof(*previous));
    if (!previous) return TEX_ALLOCATION;
    GLint program = 0, storage = 0;
    rlb_texture_status();
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_BINDING, &storage);
    rlDrawRenderBatchActive();
    rlEnableShader(id);
    for (size_t i = 0; i < length; i++) compute_bind(bindings + i, previous + i);
    int status = rlb_texture_status();
    if (!status) {
        // rlgl 6.2 dispatches without ordering prior texture fetches or subsequent consumers.
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        rlComputeShaderDispatch(x, y, z);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT |
                        GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT |
                        GL_TEXTURE_UPDATE_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
        compute_mipmaps(bindings, length);
    }
    for (size_t i = 0; i < length; i++) compute_restore(bindings + i, previous + i);
    if (previous != local) free(previous);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, storage);
    rlEnableShader(program);
    int restored = rlb_texture_status();
    return status ? status : restored;
#else
    return TEX_UNSUPPORTED;
#endif
}
