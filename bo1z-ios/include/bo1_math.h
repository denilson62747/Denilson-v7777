#pragma once

#include "bo1_types.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define DotProduct(x, y) ((x)[0] * (y)[0] + (x)[1] * (y)[1] + (x)[2] * (y)[2])
#define VectorSubtract(a, b, c) ((c)[0] = (a)[0] - (b)[0], (c)[1] = (a)[1] - (b)[1], (c)[2] = (a)[2] - (b)[2])
#define VectorAdd(a, b, c) ((c)[0] = (a)[0] + (b)[0], (c)[1] = (a)[1] + (b)[1], (c)[2] = (a)[2] + (b)[2])
#define VectorCopy(a, b) ((b)[0] = (a)[0], (b)[1] = (a)[1], (b)[2] = (a)[2])
#define VectorScale(v, s, o) ((o)[0] = (v)[0] * (s), (o)[1] = (v)[1] * (s), (o)[2] = (v)[2] * (s))
#define VectorClear(a) ((a)[0] = 0.0f, (a)[1] = 0.0f, (a)[2] = 0.0f)

#ifdef __cplusplus
extern "C" {
#endif

float VectorLength(const vec3_t v);
float VectorNormalize(vec3_t v);
void CrossProduct(const vec3_t v1, const vec3_t v2, vec3_t cross);
void AnglesToAxis(const vec3_t angles, vec3_t axis[3]);
void MatrixMultiply4x4(const float in1[4][4], const float in2[4][4], float out[4][4]);
float RadiusFromBounds(const vec3_t mins, const vec3_t maxs);

#ifdef __cplusplus
}
#endif
