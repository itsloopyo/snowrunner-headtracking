// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#include "driving_camera.h"

#include <cstring>

#include "camera_fov.h"
#include "logging.h"

namespace sr_ht {

namespace {

// How far in front of the eye the tracked target is put. The map's coordinates
// run to thousands of metres, where a float steps by about a tenth of a
// millimetre, and over a short distance that step is an angle that shakes.
constexpr float kTargetDistance = 100.0f;

// Both setters' first instructions. Neither holds a relative displacement, and
// both are identical in every build profiled.
//
//   mov rax,rsp; mov [rax+8],rbx; mov [rax+10h],rbp; mov [rax+18h],rsi; push rdi;
//   sub rsp,40h; movss xmm0,[r8]; mov rbp,rdx; subss xmm0,[rdx];
//   movss xmm1,[r8+4]; mov rdi,rcx; subss ...
constexpr std::uint8_t kLookAtHead[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18,
    0x57, 0x48, 0x83, 0xEC, 0x40, 0xF3, 0x41, 0x0F, 0x10, 0x00, 0x48, 0x8B, 0xEA, 0xF3, 0x0F,
    0x5C, 0x02, 0xF3, 0x41, 0x0F, 0x10, 0x48, 0x04, 0x48, 0x8B, 0xF9, 0xF3, 0x0F, 0x5C};

//   mov [rsp+8],rbx; push rdi; sub rsp,0B0h; xorps xmm0,xmm0; mov rdi,rcx;
//   comiss xmm1,xmm0; jbe; movss [rcx+108h],xmm1; comiss xmm2,xmm0; jbe;
//   movss [rcx+10Ch],xmm2; comiss xmm3,xmm0
//
// The two stores are where kCameraVerticalFov and kCameraAspect come from.
constexpr std::uint8_t kPerspectiveHead[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x0F, 0x57, 0xC0,
    0x48, 0x8B, 0xF9, 0x0F, 0x2F, 0xC8, 0x76, 0x08, 0xF3, 0x0F, 0x11, 0x89, 0x08, 0x01, 0x00, 0x00,
    0x0F, 0x2F, 0xD0, 0x76, 0x08, 0xF3, 0x0F, 0x11, 0x91, 0x0C, 0x01, 0x00, 0x00, 0x0F, 0x2F, 0xD8};

constexpr std::size_t kCallBytes = 5;

// Whether the instruction that returns to `return_rva` is a call to `callee_rva`.
bool ReturnsFrom(const std::uint8_t* image, std::size_t size, unsigned return_rva, unsigned callee_rva) {
    if (return_rva < kCallBytes || return_rva > size || image[return_rva - kCallBytes] != 0xE8) return false;
    std::int32_t displacement = 0;
    std::memcpy(&displacement, image + return_rva - sizeof(displacement), sizeof(displacement));
    return static_cast<std::int64_t>(return_rva) + displacement == callee_rva;
}

template <std::size_t N>
bool StartsWith(const std::uint8_t* image, std::size_t size, unsigned rva, const std::uint8_t (&head)[N]) {
    return rva < size && size - rva >= N && std::memcmp(image + rva, head, N) == 0;
}

float ReadFloat(const void* camera, std::size_t offset) {
    float value = 0.0f;
    std::memcpy(&value, static_cast<const std::uint8_t*>(camera) + offset, sizeof(value));
    return value;
}

}  // namespace

CameraAim TrackedAim(LookAtFn look_at, const float eye[3], const float target[3], const float up[3],
                     const HeadPose& pose, bool world_yaw) {
    // Built by the game's own routine into a record of our own, so the axes are
    // exactly the ones it would have drawn, its handling of an up that runs
    // along the view included, and no other thread sees the untracked view.
    alignas(16) std::uint8_t scratch[kCameraRecordBytes] = {};
    look_at(scratch, eye, target, up);
    float view[kCameraMatrixFloats];
    std::memcpy(view, scratch, sizeof(view));

    CameraAim aim{};
    std::memcpy(aim.eye, eye, sizeof(aim.eye));
    ApplyHeadPose(view, aim.eye, pose, world_yaw);
    for (int row = 0; row < 3; ++row) {
        aim.up[row] = view[row * 4 + 1];
        aim.target[row] = aim.eye[row] + view[row * 4 + 2] * kTargetDistance;
    }
    return aim;
}

bool CheckDrivingCamera(const std::uint8_t* image, std::size_t size, const builds::OffsetTable& offsets,
                        std::string& error) {
    if (!StartsWith(image, size, offsets.camera_look_at_rva, kLookAtHead)) {
        error = "the camera LookAt does not subtract its eye from its target";
    } else if (!StartsWith(image, size, offsets.camera_perspective_rva, kPerspectiveHead)) {
        error = "the camera's perspective setter does not store a field of view and an aspect";
    } else if (!ReturnsFrom(image, size, offsets.driving_opening_return_rva, offsets.camera_perspective_rva)) {
        error = "the driving camera does not open with a perspective call where the profile says";
    } else if (!ReturnsFrom(image, size, offsets.driving_look_at_return_rva, offsets.camera_look_at_rva)) {
        error = "the driving camera does not call LookAt where the profile says";
    } else if (!ReturnsFrom(image, size, offsets.driving_perspective_return_rva, offsets.camera_perspective_rva)) {
        error = "the driving camera does not set its perspective where the profile says";
    } else if (offsets.driving_opening_return_rva >= offsets.driving_look_at_return_rva
               || offsets.driving_look_at_return_rva >= offsets.driving_perspective_return_rva) {
        error = "the driving camera's calls are not in the order it makes them";
    } else {
        return true;
    }
    return false;
}

void* DrivingCamera::LookAt(std::uintptr_t caller, void* camera, const float* eye, const float* target,
                            const float* up) {
    if (caller != returns_.look_at) return original_look_at(camera, eye, target, up);
    if (!logged_active_) {
        logged_active_ = true;
        Log::Line("[camera] drive camera active");
    }

    view_changed_ = false;
    HeadPose pose;
    bool world_yaw = false;
    if (!pose_source_(pose, world_yaw)) return original_look_at(camera, eye, target, up);

    const CameraAim aim = TrackedAim(original_look_at, eye, target, up, pose, world_yaw);
    void* const result = original_look_at(camera, aim.eye, aim.target, aim.up);
    std::memcpy(clean_.eye, eye, sizeof(clean_.eye));
    std::memcpy(clean_.target, target, sizeof(clean_.target));
    std::memcpy(clean_.up, up, sizeof(clean_.up));
    std::memcpy(written_view_, camera, sizeof(written_view_));
    view_changed_ = true;
    return result;
}

void* DrivingCamera::Perspective(std::uintptr_t caller, void* camera, float vertical_fov, float aspect, float z_near,
                                 float z_far, int flags, const void* depth_range) {
    if (caller == returns_.opening) {
        PutBackTheView(camera);
        vertical_fov = GameVerticalFov(camera, vertical_fov);
    } else if (caller == returns_.perspective) {
        const float shape = aspect > 0.0f ? aspect : ReadFloat(camera, kCameraAspect);
        const float game_vertical = vertical_fov;
        if (fov_degrees_ > 0.0f) {
            vertical_fov = VerticalFovForHorizontal(fov_degrees_, shape);
            fov_changed_ = true;
            game_vertical_fov_ = game_vertical;
            written_vertical_fov_ = vertical_fov;
        }
        LogFieldOfViewOnce(game_vertical, vertical_fov, shape);
    }
    return original_perspective(camera, vertical_fov, aspect, z_near, z_far, flags, depth_range);
}

// Both of these leave a camera alone that something else has set since: the map
// and the garage put views of their own into the same record.
void DrivingCamera::PutBackTheView(void* camera) {
    if (view_changed_ && std::memcmp(camera, written_view_, sizeof(written_view_)) == 0) {
        original_look_at(camera, clean_.eye, clean_.target, clean_.up);
    }
    view_changed_ = false;
}

float DrivingCamera::GameVerticalFov(const void* camera, float vertical_fov) {
    const bool ours = fov_changed_ && ReadFloat(camera, kCameraVerticalFov) == written_vertical_fov_;
    fov_changed_ = false;
    return ours ? game_vertical_fov_ : vertical_fov;
}

// Once, on the first driving frame. The angles the game asked for are printed
// whether Fov is set or not, because they are the numbers a player needs before
// they can choose one. The view drawn first is whichever the player was in, so
// this is the cabin's angles or the chase camera's, not both.
void DrivingCamera::LogFieldOfViewOnce(float game_vertical, float drawn_vertical, float aspect) {
    if (logged_fov_) return;
    logged_fov_ = true;

    const float horizontal = HorizontalFov(game_vertical, aspect) * kRadiansToDegrees;
    const float vertical = game_vertical * kRadiansToDegrees;
    if (fov_degrees_ <= 0.0f) {
        Log::Line("[camera] this view renders %.1f degrees across the frame and %.1f down it; "
                  "Fov is off, so the game's own Field of View settings are left alone",
                  horizontal, vertical);
        return;
    }
    Log::Line("[camera] Fov=%.1f: horizontal %.1f -> %.1f degrees, vertical %.1f -> %.1f",
              fov_degrees_, horizontal, HorizontalFov(drawn_vertical, aspect) * kRadiansToDegrees,
              vertical, drawn_vertical * kRadiansToDegrees);
}

}  // namespace sr_ht
