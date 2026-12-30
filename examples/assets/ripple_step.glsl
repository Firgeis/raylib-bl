#version 430 core

layout(local_size_x = 16, local_size_y = 16) in;
layout(std430, binding = 0) readonly buffer Current { vec2 cells[]; };
layout(std430, binding = 1) writeonly buffer Next { vec2 updated[]; };
uniform ivec2 grid;
uniform vec3 drop;
uniform bool clearTank;

float heightAt(ivec2 p)
{
    p = clamp(p, ivec2(0), grid - 1);
    return cells[p.y * grid.x + p.x].x;
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, grid))) return;
    int i = p.y * grid.x + p.x;
    if (clearTank) {
        updated[i] = vec2(0.0);
        return;
    }

    float height = cells[i].x;
    float laplacian = heightAt(p + ivec2(1, 0)) + heightAt(p - ivec2(1, 0))
                    + heightAt(p + ivec2(0, 1)) + heightAt(p - ivec2(0, 1)) - 4.0 * height;
    float velocity = cells[i].y + 0.44 * laplacian;
    if (drop.z > 0.0) {
        vec2 d = (vec2(p) + 0.5 - drop.xy) / 4.0;
        float r2 = dot(d, d);
        velocity += drop.z * (1.0 - r2) * exp(-r2);
    }
    updated[i] = 0.993 * vec2(height + velocity, velocity);
}
