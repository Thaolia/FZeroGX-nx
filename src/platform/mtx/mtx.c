/*
 * The functions of the SDK's MTX library (dol/mtx/mtx.c in the decomp) that game code calls.
 * That source does not build outside CodeWarrior: its matrix routines are paired-single assembly.
 * The port provides the whole file instead, from the library's documented maths. Matrices are
 * the SDK's Mtx, 3 rows of 4 floats (rotation/scale in columns 0-2, translation in column 3), passed
 * as untyped pointers the way the game declares them.
 *
 * The two light projections build texture matrices for projected textures (shadows, lights): a
 * point in view space maps to (s * q, t * q, q) with q = -z, so after the divide s and t fall in
 * [0, 1] across the frustum. Their row 2 is (0, 0, -1, 0) and they have no translation column.
 */
#include <math.h>

/* The decomp's tan (dol/fn_800885B8.c: (f32)fn_800884C0, the SDK's tanf over its own libm C): retail's
 * C_MTXLightPerspective calls it, and newlib's tanf rounds differently in the last bit. */
float fn_800885DC(float x);

typedef float (*fzgx_mtx_rows)[4];

void PSMTXIdentity(void *m);
void PSMTXScale(void *m, float x, float y, float z);
void PSMTXQuat(void *m, const void *quat);
void fn_80015C1C(float *m, float t, float b, float l, float r, float n, float scale_s, float scale_t,
                 float trans_s, float trans_t);
void C_MTXLightPerspective(float *m, float fov_y, float aspect, float scale_s, float scale_t, float trans_s,
                           float trans_t);

static void set_rows(fzgx_mtx_rows m, float m00, float m01, float m02, float m11, float m12)
{
    m[0][0] = m00;
    m[0][1] = m01;
    m[0][2] = m02;
    m[0][3] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = m11;
    m[1][2] = m12;
    m[1][3] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = -1.0f;
    m[2][3] = 0.0f;
}

void PSMTXIdentity(void *mtx)
{
    PSMTXScale(mtx, 1.0f, 1.0f, 1.0f);
}

void PSMTXScale(void *mtx, float x, float y, float z)
{
    fzgx_mtx_rows m = mtx;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) m[r][c] = 0.0f;
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
}

/* The rotation of quaternion (x, y, z, w), which need not be normalised: the SDK divides by its
 * squared length. */
void PSMTXQuat(void *mtx, const void *quat)
{
    fzgx_mtx_rows m = mtx;
    const float *q = quat;
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float s = 2.0f / (x * x + y * y + z * z + w * w);
    float xs = x * s, ys = y * s, zs = z * s;
    float wx = w * xs, wy = w * ys, wz = w * zs;
    float xx = x * xs, xy = x * ys, xz = x * zs;
    float yy = y * ys, yz = y * zs, zz = z * zs;
    m[0][0] = 1.0f - (yy + zz);
    m[0][1] = xy - wz;
    m[0][2] = xz + wy;
    m[0][3] = 0.0f;
    m[1][0] = xy + wz;
    m[1][1] = 1.0f - (xx + zz);
    m[1][2] = yz - wx;
    m[1][3] = 0.0f;
    m[2][0] = xz - wy;
    m[2][1] = yz + wx;
    m[2][2] = 1.0f - (xx + yy);
    m[2][3] = 0.0f;
}

/* C_MTXLightFrustum: the frustum with near plane n and edges t, b, l, r at that plane. */
void fn_80015C1C(float *mtx, float t, float b, float l, float r, float n, float scale_s, float scale_t,
                 float trans_s, float trans_t)
{
    float w = 1.0f / (r - l), h = 1.0f / (t - b);
    set_rows((fzgx_mtx_rows)mtx, 2.0f * n * w * scale_s, 0.0f, (r + l) * w * scale_s - trans_s,
             2.0f * n * h * scale_t, (t + b) * h * scale_t - trans_t);
}

/* The symmetric frustum of vertical field of view fov_y (degrees) and aspect width / height. */
void C_MTXLightPerspective(float *mtx, float fov_y, float aspect, float scale_s, float scale_t, float trans_s,
                           float trans_t)
{
    float cot = 1.0f / fn_800885DC(fov_y * 0.5f * (float)(M_PI / 180.0));
    set_rows((fzgx_mtx_rows)mtx, cot / aspect * scale_s, 0.0f, -trans_s, cot * scale_t, -trans_t);
}
