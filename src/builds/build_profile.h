// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#pragma once

#include "cameraunlock/memory/pe_fingerprint.h"

namespace sr_ht::builds {

// Everything this mod pins to a specific SnowRunner.exe build.
struct OffsetTable {
    // The render camera's two setters: LookAt(camera, eye, target, up) and the
    // perspective (vertical FOV, aspect, near, far). Every view the game draws
    // goes through them, the player's included.
    unsigned int camera_look_at_rva;
    unsigned int camera_perspective_rva;

    // Where the driving camera's calls to them return to. One function aims the
    // player's camera in both the chase and the cabin view, and sets its
    // perspective right after. It opens with a perspective call that changes
    // nothing, before it reads the camera it wrote last frame. Which views take
    // the head pose is decided from these, because the map, the garage, photo
    // mode and the title screen write to the same camera from other code.
    unsigned int driving_opening_return_rva;
    unsigned int driving_look_at_return_rva;
    unsigned int driving_perspective_return_rva;
};

struct BuildProfile {
    const char* Name;
    cameraunlock::memory::PeFingerprint Fingerprint;
    OffsetTable Offsets;
};

// A profile with no camera addresses is a placeholder landed ahead of the
// rederive: the fingerprint routes, but the mod must stay dormant.
//
inline bool IsProfileComplete(const BuildProfile& p) {
    return p.Offsets.camera_look_at_rva != 0
        && p.Offsets.camera_perspective_rva != 0
        && p.Offsets.driving_opening_return_rva != 0
        && p.Offsets.driving_look_at_return_rva != 0
        && p.Offsets.driving_perspective_return_rva != 0;
}

}  // namespace sr_ht::builds
