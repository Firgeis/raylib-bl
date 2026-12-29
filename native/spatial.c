#include "spatial.h"
#include "raymath.h"
#include "compat/6.2/ray_box.h"
#include <float.h>
#include <stddef.h>

_Static_assert(sizeof(Vector3) == 12 && _Alignof(Vector3) == 4 && offsetof(Vector3, x) == 0 &&
               offsetof(Vector3, y) == 4 && offsetof(Vector3, z) == 8, "check Vector3");
_Static_assert(sizeof(Ray) == 24 && offsetof(Ray, position) == 0 && offsetof(Ray, direction) == 12 &&
               sizeof(BoundingBox) == 24 && offsetof(BoundingBox, min) == 0 && offsetof(BoundingBox, max) == 12,
               "check Ray and BoundingBox");
_Static_assert(sizeof(RayHit) == 28 && offsetof(RayHit, distance) == 0 && offsetof(RayHit, point) == 4 &&
               offsetof(RayHit, normal) == 16, "check RayHit");
_Static_assert(sizeof(Camera3D) == 44 && offsetof(Camera3D, position) == 0 && offsetof(Camera3D, target) == 12 &&
               offsetof(Camera3D, up) == 24 && offsetof(Camera3D, fovy) == 36 && offsetof(Camera3D, projection) == 40,
               "check NativeCamera3D");
_Static_assert(CAMERA_PERSPECTIVE == 0 && CAMERA_ORTHOGRAPHIC == 1 && CAMERA_FREE == 1 && CAMERA_ORBITAL == 2 &&
               CAMERA_FIRST_PERSON == 3 && CAMERA_THIRD_PERSON == 4, "check camera mappings");

static bool finite3(Vector3 v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static bool usable(Vector3 v)
{
    float length2 = Vector3LengthSqr(v);
    return isfinite(length2) && length2 >= FLT_MIN;
}

bool rlb_camera_basis(const Camera3D *camera)
{
    Vector3 back = Vector3Subtract(camera->position, camera->target);
    if (!usable(back) || !usable(camera->up)) return false;
    Vector3 side = Vector3CrossProduct(camera->up, Vector3Normalize(back));
    return usable(side) && Vector3LengthSqr(side) > 1e-12f*Vector3LengthSqr(camera->up);
}

void rlb_camera_view(const Camera3D *camera, Matrix *out) { *out = GetCameraMatrix(*camera); }

void rlb_project(const Camera3D *camera, const Vector3 *point, int width, int height, Vector2 *out)
{
    *out = GetWorldToScreenEx(*point, *camera, width, height);
}

void rlb_pick(const Camera3D *camera, const Vector2 *point, int width, int height, Ray *out)
{
    *out = GetScreenToWorldRayEx(*point, *camera, width, height);
}

void rlb_move_camera(Camera3D *camera, const Vector3 *movement, const Vector3 *rotation, float zoom)
{
    UpdateCameraPro(camera, *movement, *rotation, zoom);
}

bool rlb_spheres_f32(float ax, float ay, float az, float ar, float bx, float by, float bz, float br)
{
    return CheckCollisionSpheres((Vector3){ax, ay, az}, ar, (Vector3){bx, by, bz}, br);
}

bool rlb_boxes_f32(float x, float y, float z, float max_x, float max_y, float max_z, const BoundingBox *b)
{
    return CheckCollisionBoxes((BoundingBox){ {x, y, z}, {max_x, max_y, max_z} }, *b);
}

bool rlb_box_sphere(const BoundingBox *box, float x, float y, float z, float radius)
{
    return CheckCollisionBoxSphere(*box, (Vector3){x, y, z}, radius);
}

static bool unit_ray(const Ray *ray, Ray *unit)
{
    unit->position = ray->position;
    if (!finite3(ray->position) || !usable(ray->direction)) return false;
    unit->direction = Vector3Normalize(ray->direction);
    return true;
}

static bool hit(RayCollision result, RayHit *out)
{
    if (!result.hit || !isfinite(result.distance) || !finite3(result.point) || !finite3(result.normal)) return false;
    *out = (RayHit){result.distance, result.point, result.normal};
    return true;
}

bool rlb_ray_box(const Ray *ray, const BoundingBox *box, RayHit *out)
{
    Ray unit;
    return box->min.x < box->max.x && box->min.y < box->max.y && box->min.z < box->max.z &&
           unit_ray(ray, &unit) && hit(rlb_compat_ray_box(unit, *box), out);
}

bool rlb_ray_sphere(const Ray *ray, float x, float y, float z, float radius, RayHit *out)
{
    Ray unit;
    return radius > 0 && unit_ray(ray, &unit) && hit(GetRayCollisionSphere(unit, (Vector3){x,y,z}, radius), out);
}

bool rlb_mesh_hit(const Ray *ray, const NativeMesh *raw, const Matrix *transform, RayHit *out)
{
    Ray unit;
    return unit_ray(ray, &unit) && hit(GetRayCollisionMesh(unit, *raw->mesh, *transform), out);
}

bool rlb_ray_triangle(const Ray *ray, const Vector3 *a, const Vector3 *b, const Vector3 *c, RayHit *out)
{
    Ray unit;
    return unit_ray(ray, &unit) && hit(GetRayCollisionTriangle(unit, *a, *b, *c), out);
}

bool rlb_ray_quad(const Ray *ray, const Vector3 *a, const Vector3 *b, const Vector3 *c, const Vector3 *d, RayHit *out)
{
    Ray unit;
    return unit_ray(ray, &unit) && hit(GetRayCollisionQuad(unit, *a, *b, *c, *d), out);
}

void rlb_line3(const Vector3 *a, const Vector3 *b, const Color *color) { DrawLine3D(*a, *b, *color); }
void rlb_point3(const Vector3 *p, const Color *color) { DrawPoint3D(*p, *color); }
void rlb_circle3(const Vector3 *p, float radius, const Vector3 *axis, float angle, const Color *color)
{
    DrawCircle3D(*p, radius, *axis, angle, *color);
}
void rlb_triangle3(const Vector3 *a, const Vector3 *b, const Vector3 *c, const Color *color)
{
    DrawTriangle3D(*a, *b, *c, *color);
}
void rlb_strip3(const Vector3 *points, int count, const Color *color) { DrawTriangleStrip3D(points, count, *color); }
void rlb_cube(const Vector3 *position, const Vector3 *size, const Color *color) { DrawCubeV(*position, *size, *color); }
void rlb_cube_wires(const Vector3 *position, const Vector3 *size, const Color *color)
{
    DrawCubeWiresV(*position, *size, *color);
}
void rlb_sphere(const Vector3 *p, float radius, const Color *color) { DrawSphere(*p, radius, *color); }
void rlb_sphere_ex(const Vector3 *p, float radius, int rings, int slices, const Color *color)
{
    DrawSphereEx(*p, radius, rings, slices, *color);
}
void rlb_sphere_wires(const Vector3 *p, float radius, int rings, int slices, const Color *color)
{
    DrawSphereWires(*p, radius, rings, slices, *color);
}
void rlb_cylinder(const Vector3 *base, float top, float bottom, float height, int sides, const Color *color)
{
    DrawCylinder(*base, top, bottom, height, sides, *color);
}
void rlb_cylinder_wires(const Vector3 *base, float top, float bottom, float height, int sides, const Color *color)
{
    DrawCylinderWires(*base, top, bottom, height, sides, *color);
}
void rlb_cylinder_between(const Vector3 *a, const Vector3 *b, float r1, float r2, int sides, const Color *color)
{
    DrawCylinderEx(*a, *b, r1, r2, sides, *color);
}
void rlb_cylinder_between_wires(const Vector3 *a, const Vector3 *b, float r1, float r2, int sides, const Color *color)
{
    DrawCylinderWiresEx(*a, *b, r1, r2, sides, *color);
}
void rlb_capsule(const Vector3 *a, const Vector3 *b, float radius, int rings, int slices, const Color *color)
{
    DrawCapsule(*a, *b, radius, rings, slices, *color);
}
void rlb_capsule_wires(const Vector3 *a, const Vector3 *b, float radius, int rings, int slices, const Color *color)
{
    DrawCapsuleWires(*a, *b, radius, rings, slices, *color);
}
void rlb_plane(const Vector3 *p, const Vector2 *size, const Color *color) { DrawPlane(*p, *size, *color); }
void rlb_draw_ray(const Ray *ray, const Color *color) { DrawRay(*ray, *color); }
void rlb_draw_bounds(const BoundingBox *box, const Color *color) { DrawBoundingBox(*box, *color); }
