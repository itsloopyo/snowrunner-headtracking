// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "builds/build_profile.h"
#include "camera_transform.h"

namespace sr_ht {

// The render camera's LookAt(camera, eye, target, up). It writes the view matrix
// at the start of the record, reads nothing from the record, and marks the
// inverse view and the view-projection stale, so whatever reads the camera
// afterwards (culling, light and flare positions, motion blur's history, HUD
// markers) is rebuilt from the view this wrote.
using LookAtFn = void*(__fastcall*)(void* camera, const float* eye, const float* target, const float* up);

// The render camera's perspective setter. A vertical FOV (radians) or an aspect
// of 0 or less keeps the one the camera already has.
using PerspectiveFn = void*(__fastcall*)(void* camera, float vertical_fov, float aspect, float z_near, float z_far,
                                         int flags, const void* depth_range);

inline constexpr std::size_t kCameraRecordBytes = 0x134;
inline constexpr std::size_t kCameraVerticalFov = 0x108;
inline constexpr std::size_t kCameraAspect = 0x10C;

struct CameraAim {
    float eye[3];
    float target[3];
    float up[3];
};

// What to hand the game's LookAt so that it builds the view the game asked for
// with the head pose composed into it.
CameraAim TrackedAim(LookAtFn look_at, const float eye[3], const float target[3], const float up[3],
                     const HeadPose& pose, bool world_yaw);

// Whether the addresses in `offsets` hold the two setters and the driving
// camera's calls to them, so that an address that has drifted is refused before
// it is hooked.
bool CheckDrivingCamera(const std::uint8_t* image, std::size_t size, const builds::OffsetTable& offsets,
                        std::string& error);

// Composes the head pose and Fov into the driving camera's own calls and passes
// every other caller's through untouched.
//
// The game's camera then holds the tracked view until the next frame, which is
// what everything drawn needs. The driving camera is the exception: in the cabin
// view it looks at where a point ahead of the truck landed on last frame's
// screen and turns itself to keep that point in view, so a turned head would
// drag the game's own camera after it. Its opening call comes before it reads
// anything, and the camera is put back there to what the game last asked for.
class DrivingCamera {
public:
    // Fills the pose for this frame and which axis its yaw turns about. False
    // leaves the view as the game set it.
    using PoseSource = bool (*)(HeadPose& pose, bool& world_yaw);

    struct Returns {
        std::uintptr_t opening;
        std::uintptr_t look_at;
        std::uintptr_t perspective;
    };

    // `fov_degrees` is the angle to span across the width of the frame, 0 for the game's own.
    void Configure(const Returns& returns, float fov_degrees, PoseSource pose_source) {
        returns_ = returns;
        fov_degrees_ = fov_degrees;
        pose_source_ = pose_source;
    }

    void* LookAt(std::uintptr_t caller, void* camera, const float* eye, const float* target, const float* up);
    void* Perspective(std::uintptr_t caller, void* camera, float vertical_fov, float aspect, float z_near,
                      float z_far, int flags, const void* depth_range);

    LookAtFn original_look_at = nullptr;
    PerspectiveFn original_perspective = nullptr;

private:
    void PutBackTheView(void* camera);
    float GameVerticalFov(const void* camera, float vertical_fov);
    void LogFieldOfViewOnce(float game_vertical, float drawn_vertical, float aspect);

    Returns returns_{};
    float fov_degrees_ = 0.0f;
    PoseSource pose_source_ = nullptr;

    // The aim the game asked for and the view that was written instead.
    bool view_changed_ = false;
    CameraAim clean_{};
    float written_view_[kCameraMatrixFloats]{};

    bool fov_changed_ = false;
    float game_vertical_fov_ = 0.0f;
    float written_vertical_fov_ = 0.0f;

    bool logged_active_ = false;
    bool logged_fov_ = false;
};

}  // namespace sr_ht
