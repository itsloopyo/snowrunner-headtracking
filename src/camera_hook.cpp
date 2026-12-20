// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#include "camera_hook.h"

#include <windows.h>
#include <intrin.h>

#include <cstdint>
#include <string>

#include "builds/build_registry.h"
#include "driving_camera.h"
#include "headtracking_mod.h"
#include "logging.h"

#include "cameraunlock/hooks/hook_manager.h"

namespace sr_ht {

namespace {

DrivingCamera g_camera;

bool PoseAndYawMode(HeadPose& pose, bool& world_yaw) {
    world_yaw = WorldYawEnabled();
    return PoseForThisFrame(pose);
}

void* __fastcall LookAtDetour(void* camera, const float* eye, const float* target, const float* up) {
    return g_camera.LookAt(reinterpret_cast<std::uintptr_t>(_ReturnAddress()), camera, eye, target, up);
}

void* __fastcall PerspectiveDetour(void* camera, float vertical_fov, float aspect, float z_near, float z_far,
                                   int flags, const void* depth_range) {
    return g_camera.Perspective(reinterpret_cast<std::uintptr_t>(_ReturnAddress()), camera, vertical_fov, aspect,
                                z_near, z_far, flags, depth_range);
}

bool Failed(cameraunlock::hooks::HookStatus status, const char* what) {
    using cameraunlock::hooks::HookStatus;
    if (status == HookStatus::Ok) return false;
    Log::Line("[camera] %s failed: %s", what,
              cameraunlock::hooks::HookStatusToString(status));
    return true;
}

struct CameraHook {
    const char* what;
    unsigned int rva;
    void* detour;
    void** original;
};

}  // namespace

bool InstallCameraHook(float fov_degrees) {
    using cameraunlock::hooks::HookManager;

    const builds::BuildProfile& profile = builds::ActiveProfile();
    const auto module_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::string error;
    if (!CheckDrivingCamera(reinterpret_cast<const std::uint8_t*>(module_base), profile.Fingerprint.SizeOfImage,
                            profile.Offsets, error)) {
        Log::Line("[camera] %s (profile %s); no camera hooks installed", error.c_str(), profile.Name);
        return false;
    }
    g_camera.Configure({module_base + profile.Offsets.driving_opening_return_rva,
                        module_base + profile.Offsets.driving_look_at_return_rva,
                        module_base + profile.Offsets.driving_perspective_return_rva},
                       fov_degrees, &PoseAndYawMode);

    const CameraHook camera_hooks[] = {
        {"hooking the camera's LookAt", profile.Offsets.camera_look_at_rva,
         reinterpret_cast<void*>(&LookAtDetour), reinterpret_cast<void**>(&g_camera.original_look_at)},
        {"hooking the camera's perspective", profile.Offsets.camera_perspective_rva,
         reinterpret_cast<void*>(&PerspectiveDetour), reinterpret_cast<void**>(&g_camera.original_perspective)},
    };
    constexpr std::size_t kHookCount = sizeof(camera_hooks) / sizeof(camera_hooks[0]);
    void* targets[kHookCount]{};

    HookManager& hooks = HookManager::Instance();
    if (Failed(hooks.Initialize(), "MinHook init")) return false;

    // Every hook is created before any is enabled. Removing a hook that is
    // already live frees its trampoline under a game thread that may be inside
    // the detour on its way to calling it, so a failure here must only ever undo
    // hooks no thread has entered.
    for (std::size_t i = 0; i < kHookCount; ++i) {
        void* const target = reinterpret_cast<void*>(module_base + camera_hooks[i].rva);
        if (Failed(hooks.CreateHook(target, camera_hooks[i].detour, camera_hooks[i].original),
                   camera_hooks[i].what)) {
            for (std::size_t created = 0; created < i; ++created) hooks.RemoveHook(targets[created]);
            return false;
        }
        targets[i] = target;
    }

    // Disabled rather than removed on failure: a partial enable can leave a
    // thread inside a detour, and disabling keeps its trampoline valid.
    if (Failed(hooks.EnableAllHooks(), "enabling the camera hooks")) {
        for (void* const target : targets) hooks.DisableHook(target);
        return false;
    }

    Log::Line("[camera] hooked the camera's LookAt at 0x%p and perspective at 0x%p; only the driving camera's "
              "calls are changed (profile %s)", targets[0], targets[1], profile.Name);
    return true;
}

}  // namespace sr_ht
