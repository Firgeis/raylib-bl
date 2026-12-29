#include "exports.h"
#define CGLTF_IMPLEMENTATION
#define CGLTF_MALLOC(n) RL_MALLOC(n)
#define CGLTF_FREE(p) RL_FREE(p)
#include "external/cgltf.h"

enum { GLTF_LIMIT = 4096, GLTF_INVALID = 1, GLTF_SIZE = 2, GLTF_MEMORY = 3, GLTF_UNSUPPORTED = 4 };
typedef struct { void *bytes; size_t length; bool external; } GltfBlob;
typedef struct { cgltf_node *node; cgltf_primitive *primitive; } GltfPlacement;
typedef struct {
    cgltf_data *data;
    GltfBlob *files;
    GltfPlacement *placements;
    void *group;
    size_t buffers, images, materials, count;
} NativeGltf;

typedef struct { Matrix transform; uint64_t geometry, material; } NativePlacement;
_Static_assert(sizeof(NativeGltf) == 64 && offsetof(NativeGltf, buffers) == 32 && offsetof(NativeGltf, count) == 56 &&
               sizeof(NativePlacement) == 80 && offsetof(NativePlacement, geometry) == 64, "check glTF descriptors");

static int gltf_uri(char *uri, GltfBlob *file)
{
    if (!uri || !*uri) return GLTF_INVALID;
    if (strncmp(uri, "data:", 5)) {
        if (strpbrk(uri, "%\\?#")) return GLTF_UNSUPPORTED;
        *file = (GltfBlob){uri, strlen(uri), true};
        return 0;
    }
    const char *comma = strchr(uri, ',');
    if (!comma || comma - uri < 7 || memcmp(comma - 7, ";base64", 7)) return GLTF_UNSUPPORTED;
    const char *text = comma + 1;
    size_t n = strlen(text);
    if (!n || n%4) return GLTF_INVALID;
    file->length = 3*(n/4) - (text[n-1] == '=') - (text[n-2] == '=');
    cgltf_options options = {0};
    if (cgltf_load_buffer_base64(&options, file->length, text, &file->bytes) != cgltf_result_success) return GLTF_INVALID;
    return 0;
}

static int gltf_inputs(NativeGltf *doc)
{
    cgltf_data *data = doc->data;
    if (!data->asset.version || strcmp(data->asset.version, "2.0") || data->extensions_required_count ||
        data->skins_count > 1 || (!data->skins_count && data->animations_count)) return GLTF_UNSUPPORTED;
    if (data->animations_count > GLTF_LIMIT || data->buffers_count > GLTF_LIMIT || data->images_count > GLTF_LIMIT ||
        data->materials_count > GLTF_LIMIT ||
        data->nodes_count > GLTF_LIMIT || data->meshes_count > GLTF_LIMIT) return GLTF_SIZE;
    doc->buffers = data->buffers_count;
    doc->images = data->images_count;
    doc->materials = data->materials_count;
    doc->files = RL_CALLOC(doc->buffers + doc->images, sizeof(GltfBlob));
    doc->placements = RL_CALLOC(GLTF_LIMIT, sizeof(GltfPlacement));
    size_t total = 0;
    for (size_t i = 0; i < doc->buffers; i++) {
        cgltf_buffer *buffer = &data->buffers[i];
        if (!buffer->size || buffer->size > IMG_BYTES - total) return GLTF_SIZE;
        total += buffer->size;
        if (buffer->uri) {
            GltfBlob *file = doc->files + i;
            int status = gltf_uri(buffer->uri, file);
            if (status) return status;
            if (!file->external && file->length != buffer->size) return GLTF_INVALID;
            buffer->data = file->external ? RL_MALLOC(buffer->size) : file->bytes;
        } else {
            if (i || !data->bin || buffer->size > data->bin_size) return GLTF_INVALID;
            buffer->data = (void *)data->bin;
        }
    }
    for (size_t i = 0; i < data->buffer_views_count; i++) {
        cgltf_buffer_view *v = &data->buffer_views[i];
        if (v->has_meshopt_compression) return GLTF_UNSUPPORTED;
        if (!v->buffer || !v->size || v->offset > v->buffer->size || v->size > v->buffer->size - v->offset ||
            (v->stride && (v->stride%4 || v->stride > 252))) return GLTF_INVALID;
    }
    for (size_t i = 0; i < data->accessors_count; i++) {
        cgltf_accessor *a = &data->accessors[i];
        cgltf_buffer_view *v = a->buffer_view;
        if (a->is_sparse || !v) return GLTF_UNSUPPORTED;
        size_t unit = cgltf_component_size(a->component_type), width = cgltf_calc_size(a->type, a->component_type);
        if (!unit || !width || !a->count || a->stride < width || a->stride%unit || a->offset > v->size ||
            ((uintptr_t)v->buffer->data + v->offset + a->offset)%unit || width > v->size - a->offset ||
            a->count - 1 > (v->size - a->offset - width)/a->stride) return GLTF_INVALID;
    }
    for (size_t i = 0; i < doc->images; i++) {
        cgltf_image *image = &data->images[i];
        GltfBlob *file = doc->files + doc->buffers + i;
        if (image->uri) {
            int status = gltf_uri(image->uri, file);
            if (status) return status;
        } else if (image->buffer_view) {
            file->bytes = (void *)cgltf_buffer_view_data(image->buffer_view);
            file->length = image->buffer_view->size;
        } else return GLTF_INVALID;
    }
    return 0;
}

static int gltf_parse_guarded(const unsigned char *bytes, size_t length, NativeGltf *out)
{
    IMAGE_TRY(NULL);
    // cgltf retains pointers into the input (notably the GLB binary chunk).
    void *copy = RL_MALLOC(length);
    memcpy(copy, bytes, length);
    cgltf_options options = {0};
    NativeGltf doc = {0};
    if (cgltf_parse(&options, copy, length, &doc.data) != cgltf_result_success) return rlb_image_end(GLTF_INVALID, NULL);
    int status = gltf_inputs(&doc);
    if (status) return rlb_image_end(status, NULL);
    doc.group = rlb_group_commit(NULL);
    *out = doc;
    return 0;
}

int rlb_gltf_open(const unsigned char *bytes, size_t length, NativeGltf *out)
{
    if (length < 12) return GLTF_INVALID;
    if (length > IMG_BYTES) return GLTF_SIZE;
    ExportLocale locale;
    if (!rlb_export_begin(&locale)) return GLTF_MEMORY;
    int status = gltf_parse_guarded(bytes, length, out);
    rlb_export_end(locale);
    return status;
}

void rlb_gltf_close(const NativeGltf *doc) { rlb_group_release(doc->group); }

size_t rlb_gltf_size(const NativeGltf *doc, size_t index, bool *external)
{
    GltfBlob file = doc->files[index];
    *external = file.external;
    return file.length;
}

void rlb_gltf_copy(const NativeGltf *doc, size_t index, unsigned char *out, size_t size)
{
    GltfBlob file = doc->files[index];
    if (size && size == file.length) memcpy(out, file.bytes, size);
}

int rlb_gltf_supply(NativeGltf *doc, size_t index, const unsigned char *input, size_t size)
{
    cgltf_buffer *buffer = &doc->data->buffers[index];
    if (!doc->files[index].external || size < buffer->size) return GLTF_INVALID;
    memcpy(buffer->data, input, buffer->size);
    doc->files[index].external = false;
    return 0;
}

int rlb_gltf_validate(NativeGltf *doc)
{
    cgltf_data *data = doc->data;
    for (size_t i = 0; i < doc->buffers; i++) if (doc->files[i].external) return GLTF_INVALID;
    if (cgltf_validate(data) != cgltf_result_success) return GLTF_INVALID;
    return 0;
}

static bool scene_node(const cgltf_data *data, const cgltf_node *node)
{
    cgltf_scene *scene = data->scene ? data->scene : data->scenes_count ? data->scenes : NULL;
    if (!scene) return true;
    while (node->parent) node = node->parent;
    for (size_t i = 0; i < scene->nodes_count; i++) if (scene->nodes[i] == node) return true;
    return false;
}

int rlb_gltf_scene(NativeGltf *doc)
{
    cgltf_data *data = doc->data;
    for (size_t i = 0; i < data->nodes_count; i++) {
        cgltf_node *node = &data->nodes[i];
        if (!node->mesh || !scene_node(data, node)) continue;
        if (node->has_mesh_gpu_instancing) return GLTF_UNSUPPORTED;
        for (size_t j = 0; j < node->mesh->primitives_count; j++) {
            cgltf_primitive *p = &node->mesh->primitives[j];
            if (p->type != cgltf_primitive_type_triangles || p->targets_count || p->has_draco_mesh_compression)
                return GLTF_UNSUPPORTED;
            if (doc->count == GLTF_LIMIT) return GLTF_SIZE;
            doc->placements[doc->count++] = (GltfPlacement){node, p};
        }
    }
    return doc->count ? 0 : GLTF_INVALID;
}

int rlb_gltf_surface(const NativeGltf *doc, size_t index, Color *out, size_t *image, bool *double_sided)
{
    cgltf_material *material = &doc->data->materials[index];
    *double_sided = material->double_sided;
    *out = WHITE;
    *image = 0;
    if (!material->has_pbr_metallic_roughness) return 0;
    cgltf_pbr_metallic_roughness *pbr = &material->pbr_metallic_roughness;
    unsigned char channels[4];
    for (int i = 0; i < 4; i++) {
        float x = pbr->base_color_factor[i];
        if (!(x >= 0 && x <= 1)) return GLTF_INVALID;
        channels[i] = (unsigned char)(255*x + 0.5f);
    }
    memcpy(out, channels, sizeof(channels));
    cgltf_texture_view view = pbr->base_color_texture;
    if (view.texture) {
        if (!view.texture->image || view.texcoord || view.has_transform) return GLTF_UNSUPPORTED;
        *image = 1 + (size_t)(view.texture->image - doc->data->images);
    }
    return 0;
}

static Matrix gltf_matrix(const float m[16])
{
    return (Matrix){m[0],m[4],m[8],m[12], m[1],m[5],m[9],m[13], m[2],m[6],m[10],m[14], m[3],m[7],m[11],m[15]};
}

void rlb_gltf_part(const NativeGltf *doc, size_t index, NativePlacement *out)
{
    GltfPlacement item = doc->placements[index];
    cgltf_mesh *mesh = item.node->mesh;
    float m[16];
    cgltf_node_transform_world(item.node, m);
    out->transform = gltf_matrix(m);
    out->geometry = ((uint64_t)(mesh - doc->data->meshes) << 32) | (uint64_t)(item.primitive - mesh->primitives);
    if (item.node->skin) {
        out->geometry |= UINT64_C(1) << 63;
        out->transform = MatrixIdentity();
    }
    out->material = item.primitive->material ? 1 + (uint64_t)(item.primitive->material - doc->data->materials) : 0;
}

int rlb_gltf_mesh(const NativeGltf *doc, size_t index, NativeMesh *out)
{
    cgltf_primitive *p = doc->placements[index].primitive;
    const cgltf_accessor *pos = cgltf_find_accessor(p, cgltf_attribute_type_position, 0);
    const cgltf_accessor *normal = cgltf_find_accessor(p, cgltf_attribute_type_normal, 0);
    const cgltf_accessor *uv = cgltf_find_accessor(p, cgltf_attribute_type_texcoord, 0);
    if (!pos || pos->type != cgltf_type_vec3 || pos->component_type != cgltf_component_type_r_32f ||
        (normal && normal->type != cgltf_type_vec3) || (uv && uv->type != cgltf_type_vec2)) return MESH_TOPOLOGY;
    size_t total = p->indices ? p->indices->count : pos->count;
    if (total%3 || total < 3 || pos->count < 3) return MESH_TOPOLOGY;
    if (pos->count > MESH_LIMIT || total > 3*MESH_LIMIT || (p->indices && pos->count > 65536)) return IMG_LIMIT;
    IMAGE_TRY(NULL);
    Mesh mesh = {.vertexCount = (int)pos->count, .triangleCount = (int)(total/3)};
    mesh.vertices = RL_MALLOC(pos->count*sizeof(Vector3));
    mesh.normals = RL_CALLOC(pos->count, sizeof(Vector3));
    mesh.texcoords = RL_CALLOC(pos->count, sizeof(Vector2));
    for (size_t i = 0; i < pos->count; i++) {
        mesh.normals[3*i+1] = 1;
        if (!cgltf_accessor_read_float(pos, i, mesh.vertices + 3*i, 3) ||
            (normal && !cgltf_accessor_read_float(normal, i, mesh.normals + 3*i, 3)) ||
            (uv && !cgltf_accessor_read_float(uv, i, mesh.texcoords + 2*i, 2))) return rlb_image_end(MESH_TOPOLOGY, NULL);
    }
    if (p->indices) {
        mesh.indices = RL_MALLOC(total*sizeof(unsigned short));
        for (size_t i = 0; i < total; i++) {
            size_t n = cgltf_accessor_read_index(p->indices, i);
            if (n >= pos->count) return rlb_image_end(IMG_BOUNDS, NULL);
            mesh.indices[i] = (unsigned short)n;
        }
    }
    return commit_mesh(mesh, out);
}
