#define RAYMATH_STATIC_INLINE
#include "raymath.h"
#include "measure.h"
#include <string.h>

typedef struct {
    float t;
    Vector2 p;
    Vector3 v;
    Vector4 h;
    Quaternion q;
    Matrix m;
} Input;

typedef struct { Vector3 first, second; } Pair;
typedef struct { Vector3 axis; float radians; } AxisAngle;
typedef struct { Vector3 translation; Quaternion rotation; Vector3 scale; } Parts;

static Input inputs[579];

static Input input(unsigned i)
{
    float t = (i + 0.5f)/256.0f;
    float x = 2*t - 1, y = ((i*73)%256)/128.0f - 0.99609375f, z = ((i*151)%256)/128.0f - 0.99609375f;
    Vector2 p = Vector2Normalize((Vector2){x, y});
    Vector3 v = Vector3Normalize((Vector3){x, y, z});
    Vector4 h = {x, y, z, 1.25f - t};
    Quaternion q = QuaternionNormalize(h);
    Matrix m = QuaternionToMatrix(q);
    m.m12 = y;
    m.m13 = z;
    m.m14 = x;
    return (Input){ t, p, v, h, q, m };
}

static inline Pair orthonormalize(Vector3 a, Vector3 b)
{
    Vector3OrthoNormalize(&a, &b);
    return (Pair){ a, b };
}

static inline AxisAngle axis_angle(Quaternion q)
{
    AxisAngle result;
    QuaternionToAxisAngle(q, &result.axis, &result.radians);
    return result;
}

static inline Parts decompose(Matrix m)
{
    Parts result;
    MatrixDecompose(m, &result.translation, &result.rotation, &result.scale);
    return result;
}

static __attribute__((noinline)) float observe(const void *results, unsigned index, size_t stride)
{
    const unsigned char *row = (const unsigned char *)results + (index & 255)*stride;
    float score = 0.0f;
    for (size_t i = 0; i < stride/sizeof(float); ++i) {
        float component;
        memcpy(&component, row + sizeof(float)*i, sizeof(float));
        score += (i + 1)*component;
    }
    return score;
}

#ifdef USE_ADAPTER
#define CALL __attribute__((noinline))
#else
#define CALL static inline __attribute__((always_inline))
#endif

#define DEFINE(name, type, expression)                                                        \
    CALL void call_##name(const Input *a, const Input *b, type *out)                          \
    {                                                                                         \
        (void)a; (void)b;                                                                     \
        *out = (expression);                                                                  \
    }                                                                                         \
    static uint64_t run_##name(uint64_t count)                                                \
    {                                                                                         \
        type results[256];                                                                    \
        uint64_t sum = 0;                                                                     \
        for (uint64_t pass = 0; pass < count/256; ++pass) {                                   \
            uint64_t offset = pass;                                                           \
            __asm__ volatile("" : "+r"(offset));                                              \
            for (unsigned i = 0; i < 256; ++i) {                                              \
                unsigned j = i + (offset & 255);                                              \
                call_##name(&inputs[j], &inputs[j + 67], &results[i]);                         \
            }                                                                                 \
            float value = observe(results, 2*pass, sizeof(type));                              \
            sum += (1 + (pass & 255))*(uint64_t)(value*32.0f + 1048576.25f);                   \
        }                                                                                     \
        return sum/(count/65536);                                                             \
    }

static const Vector2 low2 = {-0.75f, -0.25f}, high2 = {0.5f, 0.875f};
static const Vector3 low3 = {-0.75f, -0.25f, -0.5f}, high3 = {0.5f, 0.875f, 0.25f};
static const Vector3 up = {0, 1, 0}, origin = {0};
static const Matrix projection = {1.25f,0,0,0, 0,1.75f,0,0, 0,0,-1.125f,-2.125f, 0,0,-1,0};

#define WORKLOADS(X) \
    X(Clamp, float, Clamp(a->v.x, -b->t, b->t)) \
    X(Lerp, float, Lerp(a->v.x, b->v.z, a->t)) \
    X(Normalize, float, Normalize(a->v.x, -b->t, b->t)) \
    X(Remap, float, Remap(a->v.x, -b->t, b->t, a->v.z, a->v.y)) \
    X(Wrap, float, Wrap(a->v.x, -b->t, b->t)) \
    X(FloatEquals, float, FloatEquals(a->v.x, b->v.x)) \
    X(Vector2Zero, Vector2, Vector2Zero()) \
    X(Vector2One, Vector2, Vector2One()) \
    X(Vector2Add, Vector2, Vector2Add(a->p, b->p)) \
    X(Vector2AddValue, Vector2, Vector2AddValue(a->p, b->t)) \
    X(Vector2Subtract, Vector2, Vector2Subtract(a->p, b->p)) \
    X(Vector2SubtractValue, Vector2, Vector2SubtractValue(a->p, b->t)) \
    X(Vector2Length, float, Vector2Length(a->p)) \
    X(Vector2LengthSqr, float, Vector2LengthSqr(a->p)) \
    X(Vector2DotProduct, float, Vector2DotProduct(a->p, b->p)) \
    X(Vector2CrossProduct, float, Vector2CrossProduct(a->p, b->p)) \
    X(Vector2Distance, float, Vector2Distance(a->p, b->p)) \
    X(Vector2DistanceSqr, float, Vector2DistanceSqr(a->p, b->p)) \
    X(Vector2Angle, float, Vector2Angle(a->p, b->p)) \
    X(Vector2LineAngle, float, Vector2LineAngle(a->p, b->p)) \
    X(Vector2Scale, Vector2, Vector2Scale(a->p, b->t)) \
    X(Vector2Multiply, Vector2, Vector2Multiply(a->p, b->p)) \
    X(Vector2Negate, Vector2, Vector2Negate(a->p)) \
    X(Vector2Divide, Vector2, Vector2Divide(a->p, b->p)) \
    X(Vector2Normalize, Vector2, Vector2Normalize(a->p)) \
    X(Vector2Transform, Vector2, Vector2Transform(a->p, b->m)) \
    X(Vector2Lerp, Vector2, Vector2Lerp(a->p, b->p, a->t)) \
    X(Vector2Reflect, Vector2, Vector2Reflect(a->p, b->p)) \
    X(Vector2Min, Vector2, Vector2Min(a->p, b->p)) \
    X(Vector2Max, Vector2, Vector2Max(a->p, b->p)) \
    X(Vector2Rotate, Vector2, Vector2Rotate(a->p, b->v.z)) \
    X(Vector2MoveTowards, Vector2, Vector2MoveTowards(a->p, b->p, a->t)) \
    X(Vector2Invert, Vector2, Vector2Invert(a->p)) \
    X(Vector2Clamp, Vector2, Vector2Clamp(a->p, low2, high2)) \
    X(Vector2ClampValue, Vector2, Vector2ClampValue(a->p, 0.25f, 0.5f + b->t)) \
    X(Vector2Equals, float, Vector2Equals(a->p, b->p)) \
    X(Vector2Refract, Vector2, Vector2Refract(a->p, b->p, 1.25f)) \
    X(Vector3Zero, Vector3, Vector3Zero()) \
    X(Vector3One, Vector3, Vector3One()) \
    X(Vector3Add, Vector3, Vector3Add(a->v, b->v)) \
    X(Vector3AddValue, Vector3, Vector3AddValue(a->v, b->t)) \
    X(Vector3Subtract, Vector3, Vector3Subtract(a->v, b->v)) \
    X(Vector3SubtractValue, Vector3, Vector3SubtractValue(a->v, b->t)) \
    X(Vector3Scale, Vector3, Vector3Scale(a->v, b->t)) \
    X(Vector3Multiply, Vector3, Vector3Multiply(a->v, b->v)) \
    X(Vector3CrossProduct, Vector3, Vector3CrossProduct(a->v, b->v)) \
    X(Vector3Perpendicular, Vector3, Vector3Perpendicular(a->v)) \
    X(Vector3Length, float, Vector3Length(a->v)) \
    X(Vector3LengthSqr, float, Vector3LengthSqr(a->v)) \
    X(Vector3DotProduct, float, Vector3DotProduct(a->v, b->v)) \
    X(Vector3Distance, float, Vector3Distance(a->v, b->v)) \
    X(Vector3DistanceSqr, float, Vector3DistanceSqr(a->v, b->v)) \
    X(Vector3Angle, float, Vector3Angle(a->v, b->v)) \
    X(Vector3Negate, Vector3, Vector3Negate(a->v)) \
    X(Vector3Divide, Vector3, Vector3Divide(a->v, b->v)) \
    X(Vector3Normalize, Vector3, Vector3Normalize(a->v)) \
    X(Vector3Project, Vector3, Vector3Project(a->v, b->v)) \
    X(Vector3Reject, Vector3, Vector3Reject(a->v, b->v)) \
    X(Vector3OrthoNormalize, Pair, orthonormalize(a->v, b->v)) \
    X(Vector3Transform, Vector3, Vector3Transform(a->v, b->m)) \
    X(Vector3RotateByQuaternion, Vector3, Vector3RotateByQuaternion(a->v, b->q)) \
    X(Vector3RotateByAxisAngle, Vector3, Vector3RotateByAxisAngle(a->v, b->v, a->t)) \
    X(Vector3MoveTowards, Vector3, Vector3MoveTowards(a->v, b->v, a->t)) \
    X(Vector3Lerp, Vector3, Vector3Lerp(a->v, b->v, a->t)) \
    X(Vector3CubicHermite, Vector3, Vector3CubicHermite(a->v, low3, b->v, high3, a->t)) \
    X(Vector3Reflect, Vector3, Vector3Reflect(a->v, b->v)) \
    X(Vector3Min, Vector3, Vector3Min(a->v, b->v)) \
    X(Vector3Max, Vector3, Vector3Max(a->v, b->v)) \
    X(Vector3Barycenter, Vector3, Vector3Barycenter(a->v, low3, high3, origin)) \
    X(Vector3Unproject, Vector3, Vector3Unproject(a->v, projection, b->m)) \
    X(Vector3ToFloatV, float3, Vector3ToFloatV(a->v)) \
    X(Vector3Invert, Vector3, Vector3Invert(a->v)) \
    X(Vector3Clamp, Vector3, Vector3Clamp(a->v, low3, high3)) \
    X(Vector3ClampValue, Vector3, Vector3ClampValue(a->v, 0.25f, 0.5f + b->t)) \
    X(Vector3Equals, float, Vector3Equals(a->v, b->v)) \
    X(Vector3Refract, Vector3, Vector3Refract(a->v, b->v, 1.25f)) \
    X(Vector4Zero, Vector4, Vector4Zero()) \
    X(Vector4One, Vector4, Vector4One()) \
    X(Vector4Add, Vector4, Vector4Add(a->h, b->h)) \
    X(Vector4AddValue, Vector4, Vector4AddValue(a->h, b->t)) \
    X(Vector4Subtract, Vector4, Vector4Subtract(a->h, b->h)) \
    X(Vector4SubtractValue, Vector4, Vector4SubtractValue(a->h, b->t)) \
    X(Vector4Length, float, Vector4Length(a->h)) \
    X(Vector4LengthSqr, float, Vector4LengthSqr(a->h)) \
    X(Vector4DotProduct, float, Vector4DotProduct(a->h, b->h)) \
    X(Vector4Distance, float, Vector4Distance(a->h, b->h)) \
    X(Vector4DistanceSqr, float, Vector4DistanceSqr(a->h, b->h)) \
    X(Vector4Scale, Vector4, Vector4Scale(a->h, b->t)) \
    X(Vector4Multiply, Vector4, Vector4Multiply(a->h, b->h)) \
    X(Vector4Negate, Vector4, Vector4Negate(a->h)) \
    X(Vector4Divide, Vector4, Vector4Divide(a->h, b->h)) \
    X(Vector4Normalize, Vector4, Vector4Normalize(a->h)) \
    X(Vector4Min, Vector4, Vector4Min(a->h, b->h)) \
    X(Vector4Max, Vector4, Vector4Max(a->h, b->h)) \
    X(Vector4Lerp, Vector4, Vector4Lerp(a->h, b->h, a->t)) \
    X(Vector4MoveTowards, Vector4, Vector4MoveTowards(a->h, b->h, a->t)) \
    X(Vector4Invert, Vector4, Vector4Invert(a->h)) \
    X(Vector4Equals, float, Vector4Equals(a->h, b->h)) \
    X(MatrixDeterminant, float, MatrixDeterminant(a->m)) \
    X(MatrixTrace, float, MatrixTrace(a->m)) \
    X(MatrixTranspose, Matrix, MatrixTranspose(a->m)) \
    X(MatrixInvert, Matrix, MatrixInvert(a->m)) \
    X(MatrixIdentity, Matrix, MatrixIdentity()) \
    X(MatrixAdd, Matrix, MatrixAdd(a->m, b->m)) \
    X(MatrixSubtract, Matrix, MatrixSubtract(a->m, b->m)) \
    X(MatrixMultiply, Matrix, MatrixMultiply(a->m, b->m)) \
    X(MatrixMultiplyValue, Matrix, MatrixMultiplyValue(a->m, b->t)) \
    X(MatrixTranslate, Matrix, MatrixTranslate(a->v.x, a->v.y, a->v.z)) \
    X(MatrixRotate, Matrix, MatrixRotate(a->v, b->t)) \
    X(MatrixRotateX, Matrix, MatrixRotateX(a->v.x)) \
    X(MatrixRotateY, Matrix, MatrixRotateY(a->v.y)) \
    X(MatrixRotateZ, Matrix, MatrixRotateZ(a->v.z)) \
    X(MatrixRotateXYZ, Matrix, MatrixRotateXYZ(a->v)) \
    X(MatrixRotateZYX, Matrix, MatrixRotateZYX(a->v)) \
    X(MatrixScale, Matrix, MatrixScale(a->v.x, a->v.y, a->v.z)) \
    X(MatrixFrustum, Matrix, MatrixFrustum(-a->t, b->t, -b->t, a->t, 0.1, 100.0)) \
    X(MatrixPerspective, Matrix, MatrixPerspective(a->t + 0.5, b->t + 1.0, 0.1, 100.0)) \
    X(MatrixOrtho, Matrix, MatrixOrtho(-a->t, b->t, -b->t, a->t, 0.1, 100.0)) \
    X(MatrixLookAt, Matrix, MatrixLookAt(a->v, b->v, up)) \
    X(MatrixToFloatV, float16, MatrixToFloatV(a->m)) \
    X(QuaternionAdd, Quaternion, QuaternionAdd(a->q, b->q)) \
    X(QuaternionAddValue, Quaternion, QuaternionAddValue(a->q, b->t)) \
    X(QuaternionSubtract, Quaternion, QuaternionSubtract(a->q, b->q)) \
    X(QuaternionSubtractValue, Quaternion, QuaternionSubtractValue(a->q, b->t)) \
    X(QuaternionIdentity, Quaternion, QuaternionIdentity()) \
    X(QuaternionLength, float, QuaternionLength(a->q)) \
    X(QuaternionNormalize, Quaternion, QuaternionNormalize(a->q)) \
    X(QuaternionInvert, Quaternion, QuaternionInvert(a->q)) \
    X(QuaternionMultiply, Quaternion, QuaternionMultiply(a->q, b->q)) \
    X(QuaternionScale, Quaternion, QuaternionScale(a->q, b->t)) \
    X(QuaternionDivide, Quaternion, QuaternionDivide(a->q, b->q)) \
    X(QuaternionLerp, Quaternion, QuaternionLerp(a->q, b->q, a->t)) \
    X(QuaternionNlerp, Quaternion, QuaternionNlerp(a->q, b->q, a->t)) \
    X(QuaternionSlerp, Quaternion, QuaternionSlerp(a->q, b->q, a->t)) \
    X(QuaternionCubicHermiteSpline, Quaternion, QuaternionCubicHermiteSpline(a->q, a->h, b->q, b->h, a->t)) \
    X(QuaternionFromVector3ToVector3, Quaternion, QuaternionFromVector3ToVector3(a->v, b->v)) \
    X(QuaternionFromMatrix, Quaternion, QuaternionFromMatrix(a->m)) \
    X(QuaternionToMatrix, Matrix, QuaternionToMatrix(a->q)) \
    X(QuaternionFromAxisAngle, Quaternion, QuaternionFromAxisAngle(a->v, b->t)) \
    X(QuaternionToAxisAngle, AxisAngle, axis_angle(a->q)) \
    X(QuaternionFromEuler, Quaternion, QuaternionFromEuler(a->v.x, a->v.y, a->v.z)) \
    X(QuaternionToEuler, Vector3, QuaternionToEuler(a->q)) \
    X(QuaternionTransform, Quaternion, QuaternionTransform(a->q, b->m)) \
    X(QuaternionEquals, float, QuaternionEquals(a->q, b->q)) \
    X(MatrixCompose, Matrix, MatrixCompose(a->v, b->q, b->v)) \
    X(MatrixDecompose, Parts, decompose(a->m))

#ifdef BENCH_ARCS
CALL void sample(const Quaternion *a, const Quaternion *b, float t, Quaternion *out)
{
    *out = QuaternionSlerp(*a, *b, t);
}

static Quaternion rotations[579];

static inline __attribute__((always_inline)) uint64_t arc_sweep(uint64_t count, int manyPairs)
{
    Quaternion results[256];
    uint64_t sum = 0;
    for (uint64_t pass = 0; pass < count/256; ++pass) {
        uint64_t offset = pass;
        __asm__ volatile("" : "+r"(offset));
        offset &= 255;
        for (unsigned i = 0; i < 256; ++i) {
            unsigned j = manyPairs ? i + offset : offset;
            float t = (manyPairs ? offset : (i + offset) & 255)/256.0f;
            sample(&rotations[j], &rotations[j + 67], t, &results[i]);
        }
        float value = observe(results, 2*pass, sizeof(Quaternion));
        sum += (1 + (pass & 255))*(uint64_t)(value*32.0f + 1048576.25f);
    }
    return sum/(count/65536);
}

static uint64_t pairs(uint64_t count) { return arc_sweep(count, 1); }
static uint64_t times(uint64_t count) { return arc_sweep(count, 0); }

int main(void)
{
    for (unsigned i = 0; i < 579; ++i) rotations[i] = input(i & 255).q;
    measure("pairs_slerp", pairs);
    measure("pairs_cached", pairs);
    measure("times_slerp", times);
    measure("times_prepared", times);
}
#else
WORKLOADS(DEFINE)

int main(void)
{
    for (unsigned i = 0; i < 579; ++i) inputs[i] = input(i & 255);
#define RUN(name, type, expression) measure(#name, run_##name);
    WORKLOADS(RUN)
#undef RUN
}
#endif
