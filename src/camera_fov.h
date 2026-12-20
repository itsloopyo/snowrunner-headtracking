// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#pragma once

#include <cmath>

namespace sr_ht {

constexpr float kRadiansToDegrees = 57.29577951f;

// The same view's other angle, in radians. A frame `aspect` times as wide as it
// is tall spans `aspect` times the tangent of the vertical half-angle across its
// width, so it is the tangents that scale and never the angles.
inline float HorizontalFov(float vertical_fov, float aspect) {
    return 2.0f * std::atan(std::tan(0.5f * vertical_fov) * aspect);
}

// The vertical angle, in radians, that draws `degrees` across the width of the
// frame. The vertical angle follows the screen, so an ultrawide and a 16:9
// display asking for the same Fov span the same angle across.
inline float VerticalFovForHorizontal(float degrees, float aspect) {
    return 2.0f * std::atan(std::tan(0.5f * degrees / kRadiansToDegrees) / aspect);
}

}  // namespace sr_ht
