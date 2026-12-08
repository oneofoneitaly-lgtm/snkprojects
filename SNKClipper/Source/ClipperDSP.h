/*
    SNK Clipper - (c) SNK Projects
    curva di saturazione: lineare fino alla soglia, poi morbida (tanh) fino al tetto
*/
#pragma once
#include "../../Shared/SNKDSPCommon.h"

namespace snkcl
{
/** shape 0 = hard clip, 1 = molto morbido */
inline float clip (float x, float ceiling, float shape)
{
    const float t = ceiling * (1.0f - 0.85f * shape);       // da qui parte la curva
    const float a = std::abs (x);
    if (a <= t) return x;
    const float k = ceiling - t;
    const float y = k > 1.0e-6f ? t + k * std::tanh ((a - t) / k) : ceiling;
    return x < 0 ? -y : y;
}
}
