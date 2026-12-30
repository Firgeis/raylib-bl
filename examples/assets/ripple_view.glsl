#version 430 core

layout(local_size_x = 16, local_size_y = 16) in;
layout(std430, binding = 0) readonly buffer Current { vec2 cells[]; };
layout(rgba8, binding = 0) writeonly uniform image2D surface;
uniform bool showHeight;

float heightAt(ivec2 p)
{
    ivec2 size = imageSize(surface);
    p = clamp(p, ivec2(0), size - 1);
    return cells[p.y * size.x + p.x].x;
}

vec3 heightMap(float h)
{
    vec3 ink = vec3(0.13, 0.13, 0.29);
    vec3 crest = vec3(0.39, 1.0, 0.85);
    vec3 trough = vec3(1.0, 0.39, 0.29);
    return mix(ink, h > 0.0 ? crest : trough, 1.0 - exp(-8.0 * abs(h)));
}

vec3 water(ivec2 p)
{
    vec2 slope = vec2(heightAt(p + ivec2(1, 0)) - heightAt(p - ivec2(1, 0)),
                      heightAt(p + ivec2(0, 1)) - heightAt(p - ivec2(0, 1)));
    vec3 normal = normalize(vec3(-4.0 * slope, 1.0));
    vec2 floorPos = vec2(p) + 0.5 + 11.0 * normal.xy;
    vec2 uv = floorPos / vec2(imageSize(surface));
    vec2 edge = abs(mod(floorPos, 16.0) - 8.0);
    float seam = smoothstep(6.9, 8.0, max(edge.x, edge.y));
    vec3 pool = mix(vec3(0.05, 0.75, 0.73), vec3(0.11, 0.14, 0.51), 0.35 * uv.x + 0.65 * uv.y);
    pool += seam * vec3(0.06, 0.10, 0.12);
    float light = dot(normal, normalize(vec3(-0.6, -0.8, 0.6)));
    pool *= 0.55 + 0.90 * light;
    pool += vec3(0.18, 0.72, 0.90) * (1.0 - normal.z);
    pool += vec3(0.28, 0.91, 0.92) * smoothstep(0.64, 0.98, light);
    return mix(pool, vec3(1.0, 0.96, 0.71), smoothstep(0.93, 1.0, light));
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, imageSize(surface)))) return;
    vec3 color = showHeight ? heightMap(heightAt(p)) : water(p);
    imageStore(surface, p, vec4(color, 1.0));
}
