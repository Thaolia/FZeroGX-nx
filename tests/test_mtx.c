/* The port's MTX functions against hand-worked matrices: identity, scale, quaternion rotations
 * (normalised and not), and the two light projections, checked both as matrices and by
 * projecting frustum corners to texture coordinates. */
#include <math.h>
#include <stdio.h>

void PSMTXIdentity(void *m);
void PSMTXScale(void *m, float x, float y, float z);
void PSMTXQuat(void *m, const void *quat);
void fn_80015C1C(float *m, float t, float b, float l, float r, float n, float scale_s, float scale_t,
                 float trans_s, float trans_t);
void C_MTXLightPerspective(float *m, float fov_y, float aspect, float scale_s, float scale_t, float trans_s,
                           float trans_t);

/* The decomp's tan, which mtx.c calls (the host test stands in with libm's). */
float fn_800885DC(float x) { return tanf(x); }

static int g_fail;

static void check(int line, const float m[3][4], const float want[3][4])
{
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++)
            if (fabsf(m[r][c] - want[r][c]) > 1e-5f) {
                fprintf(stderr, "%s:%d: [%d][%d] = %g, want %g\n", __FILE__, line, r, c, m[r][c], want[r][c]);
                g_fail = 1;
            }
}
#define CHECK_MTX(m, ...) check(__LINE__, m, (const float[3][4]){ __VA_ARGS__ })

/* (s, t) of view-space point p through texture matrix m, after the divide by q */
static void project(const float m[3][4], float x, float y, float z, float *s, float *t)
{
    float q = m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3];
    *s = (m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3]) / q;
    *t = (m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3]) / q;
}

static void check_st(int line, const float m[3][4], float x, float y, float z, float ws, float wt)
{
    float s, t;
    project(m, x, y, z, &s, &t);
    if (fabsf(s - ws) > 1e-5f || fabsf(t - wt) > 1e-5f) {
        fprintf(stderr, "%s:%d: (%g, %g, %g) -> (%g, %g), want (%g, %g)\n", __FILE__, line, x, y, z, s, t, ws, wt);
        g_fail = 1;
    }
}
#define CHECK_ST(...) check_st(__LINE__, __VA_ARGS__)

int main(void)
{
    float m[3][4];

    for (int i = 0; i < 12; i++) m[i / 4][i % 4] = 7.0f; /* every element must be written */
    PSMTXIdentity(m);
    CHECK_MTX(m, { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 });
    PSMTXScale(m, 2, 3, 4);
    CHECK_MTX(m, { 2, 0, 0, 0 }, { 0, 3, 0, 0 }, { 0, 0, 4, 0 });

    /* 90 degrees about z: (sin 45, cos 45) = (0.7071, 0.7071); x goes to y */
    const float rz[4] = { 0, 0, 0.70710678f, 0.70710678f };
    PSMTXQuat(m, rz);
    CHECK_MTX(m, { 0, -1, 0, 0 }, { 1, 0, 0, 0 }, { 0, 0, 1, 0 });
    /* 90 degrees about x, unnormalised (length 2): y goes to z */
    const float rx[4] = { 1.41421356f, 0, 0, 1.41421356f };
    PSMTXQuat(m, rx);
    CHECK_MTX(m, { 1, 0, 0, 0 }, { 0, 0, -1, 0 }, { 0, 1, 0, 0 });
    /* 120 degrees about (1, 1, 1): x -> y -> z -> x */
    const float r3[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    PSMTXQuat(m, r3);
    CHECK_MTX(m, { 0, 0, 1, 0 }, { 1, 0, 0, 0 }, { 0, 1, 0, 0 });

    /* light frustum t 1, b -1, l -2, r 2, n 1, scale and translation 0.5 (the usual [-1, 1] to
     * [0, 1]): row 0 = (2 * 1 / 4 * 0.5, 0, 0 * 0.5 - 0.5, 0), row 1 = (0, 2 / 2 * 0.5, -0.5, 0) */
    fn_80015C1C(&m[0][0], 1, -1, -2, 2, 1, 0.5f, 0.5f, 0.5f, 0.5f);
    CHECK_MTX(m, { 0.25f, 0, -0.5f, 0 }, { 0, 0.5f, -0.5f, 0 }, { 0, 0, -1, 0 });
    CHECK_ST(m, -2, -1, -1, 0, 0); /* near plane corners land on the texture's corners */
    CHECK_ST(m, 2, 1, -1, 1, 1);
    CHECK_ST(m, 0, 0, -5, 0.5f, 0.5f);
    CHECK_ST(m, 4, 2, -2, 1, 1);   /* the far corner of the same frustum */
    /* off-centre: l 0, r 4, t 3, b 1 at n 2, scale 1 and translation 0 */
    fn_80015C1C(&m[0][0], 3, 1, 0, 4, 2, 1, 1, 0, 0);
    CHECK_MTX(m, { 1, 0, 1, 0 }, { 0, 2, 2, 0 }, { 0, 0, -1, 0 });

    /* light perspective, 90 degrees (cot 1), aspect 2, scale and translation 0.5 */
    C_MTXLightPerspective(&m[0][0], 90, 2, 0.5f, 0.5f, 0.5f, 0.5f);
    CHECK_MTX(m, { 0.25f, 0, -0.5f, 0 }, { 0, 0.5f, -0.5f, 0 }, { 0, 0, -1, 0 });
    CHECK_ST(m, 2, 1, -1, 1, 1); /* same frustum as the first light frustum */
    /* 60 degrees: cot 30 = sqrt 3; distinct scales and translations per axis */
    C_MTXLightPerspective(&m[0][0], 60, 1, 2, 3, 0.25f, 0.75f);
    CHECK_MTX(m, { 3.4641016f, 0, -0.25f, 0 }, { 0, 5.1961524f, -0.75f, 0 }, { 0, 0, -1, 0 });

    if (g_fail) return 1;
    puts("test_mtx: OK");
    return 0;
}
