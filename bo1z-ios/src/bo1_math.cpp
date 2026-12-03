#include "bo1_math.h"
#include <math.h>

float VectorLength(const vec3_t v) {
    return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

float VectorNormalize(vec3_t v) {
    float length = VectorLength(v);
    if (length > 0.00001f) {
        float ilength = 1.0f / length;
        v[0] *= ilength;
        v[1] *= ilength;
        v[2] *= ilength;
    }
    return length;
}

void CrossProduct(const vec3_t v1, const vec3_t v2, vec3_t cross) {
    cross[0] = v1[1] * v2[2] - v1[2] * v2[1];
    cross[1] = v1[2] * v2[0] - v1[0] * v2[2];
    cross[2] = v1[0] * v2[1] - v1[1] * v2[0];
}

void AnglesToAxis(const vec3_t angles, vec3_t axis[3]) {
    float angle;
    float sr, sp, sy, cr, cp, cy;

    angle = angles[1] * (float)(M_PI * 2.0 / 360.0);
    sy = sinf(angle);
    cy = cosf(angle);

    angle = angles[0] * (float)(M_PI * 2.0 / 360.0);
    sp = sinf(angle);
    cp = cosf(angle);

    angle = angles[2] * (float)(M_PI * 2.0 / 360.0);
    sr = sinf(angle);
    cr = cosf(angle);

    axis[0][0] = cp * cy;
    axis[0][1] = cp * sy;
    axis[0][2] = -sp;

    axis[1][0] = sr * sp * cy + cr * -sy;
    axis[1][1] = sr * sp * sy + cr * cy;
    axis[1][2] = sr * cp;

    axis[2][0] = (cr * sp * cy + -sr * -sy);
    axis[2][1] = (cr * sp * sy + -sr * cy);
    axis[2][2] = cr * cp;
}

void MatrixMultiply4x4(const float in1[4][4], const float in2[4][4], float out[4][4]) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            out[i][j] = in1[i][0] * in2[0][j] +
                        in1[i][1] * in2[1][j] +
                        in1[i][2] * in2[2][j] +
                        in1[i][3] * in2[3][j];
        }
    }
}

float RadiusFromBounds(const vec3_t mins, const vec3_t maxs) {
    vec3_t corner;
    for (int i = 0; i < 3; i++) {
        corner[i] = fabsf(mins[i]) > fabsf(maxs[i]) ? fabsf(mins[i]) : fabsf(maxs[i]);
    }
    return VectorLength(corner);
}
