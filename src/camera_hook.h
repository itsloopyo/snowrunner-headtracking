// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#pragma once

namespace sr_ht {

// Composes the head pose and Fov into the driving camera as the game sets it, so
// every part of the frame is built from the view the player sees. Menus, the
// map and the garage set their own views and are left alone. A paused game keeps
// the last view it drew, and photo mode starts from it. Installation failure
// leaves no hook enabled.
//
// `fov_degrees` is CameraUnlock.ini's [Camera] Fov - the angle the frame should
// span across its width - already held at 0 or inside 30..140 by the table's
// FovCodec.
bool InstallCameraHook(float fov_degrees);

}  // namespace sr_ht
