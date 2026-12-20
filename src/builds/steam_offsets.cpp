// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#include "builds/build_profile.h"

// Every Steam build profile lives here, append-only. Never edit an existing
// profile's numbers to "fix" a patch and never delete one: a user who has held
// back on an older build must keep matching their old profile from the same
// mod binary. Adding a profile is the only correct response to a patch.

namespace sr_ht::builds {

// SnowRunner, Steam app 1465360, Sources\Bin\SnowRunner.exe built
// 2026-07-22 08:15:01 UTC.
//
// Every address is relative to the module as the loader maps it. The render
// record layout and both player-view call sites were measured in the running
// game in exterior and cabin views.
extern const BuildProfile kSteamProfile_20260722 = {
    "steam-win64-20260722",
    { 0x6A607C05, 0x02E02000, 0x02C9F69B },
    {
        /* camera_look_at_rva             */ 0x00DA1D20,
        /* camera_perspective_rva         */ 0x00DA1E60,
        /* driving_opening_return_rva     */ 0x0085F30D,
        /* driving_look_at_return_rva     */ 0x00860EB9,
        /* driving_perspective_return_rva */ 0x00860FF3,
    },
};

// Steam build 25529130, Sources\Bin\SnowRunner.exe built 2026-09-24 14:10:37
// UTC. Every function and call site was carried from steam-win64-20260722 by
// its instruction bytes with relative displacements wildcarded, each a single
// hit. Startup discovery on this image resolves the getter, rays, motion-blur
// call site, inverse and record offsets to the same values, and the drive
// update is also slot 4 of combineDriveCameraAction@combine's vtable.
extern const BuildProfile kSteamProfile_20260924 = {
    "steam-win64-20260924",
    { 0x6AB52F5D, 0x02E06000, 0x02CA3EF8 },
    {
        /* camera_look_at_rva             */ 0x00DA3430,
        /* camera_perspective_rva         */ 0x00DA3570,
        /* driving_opening_return_rva     */ 0x0085F63D,
        /* driving_look_at_return_rva     */ 0x008611E9,
        /* driving_perspective_return_rva */ 0x00861323,
    },
};

// Steam build 26218478, Sources\Bin\SnowRunner.exe built 2026-10-23 16:07:03
// UTC. Every function and call site was carried from steam-win64-20260924 by
// its instruction bytes with relative displacements wildcarded, each a single
// hit. Startup discovery on this image resolves the getter, rays, motion-blur
// call site, inverse and record offsets to the same values, and the drive
// update is also slot 4 of combineDriveCameraAction@combine's vtable.
extern const BuildProfile kSteamProfile_20261023 = {
    "steam-win64-20261023",
    { 0x6ADB8627, 0x02E07000, 0x02CA649C },
    {
        /* camera_look_at_rva             */ 0x00DA33A0,
        /* camera_perspective_rva         */ 0x00DA34E0,
        /* driving_opening_return_rva     */ 0x0085F5AD,
        /* driving_look_at_return_rva     */ 0x00861159,
        /* driving_perspective_return_rva */ 0x00861293,
    },
};

}  // namespace sr_ht::builds
