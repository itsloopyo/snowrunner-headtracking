// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#include "builds/build_profile.h"

// Every Game Pass (GDK) build profile lives here, append-only, and separately
// from the Steam ones. A store variant is a different link of the same source:
// same code, different addresses, its own PE fingerprint. Never merge the two
// files and never edit a shipped profile's numbers.

namespace sr_ht::builds {

// SnowRunner, Microsoft Store / PC Game Pass package
// FocusHomeInteractiveSA.SnowRunnerWindows10 1.0.153.0, Content\SnowRunner.exe
// built 2026-07-22 08:20:09 UTC - five minutes after the Steam build of the
// same day, from the same source.
//
// The exe cannot be read off disk: the Xbox app keeps package content in a
// container only the gaming services stack can open, so these addresses were
// carried over from the Steam profile against a dump of the GDK image taken
// from inside the running process. Each function was matched on its own
// instruction bytes with every linker-movable field (RIP-relative
// displacements, relative branch targets) wildcarded, and each call site on the
// code around the call plus the identity of the callee.
// drive_camera_update_rva is also vtable slot 4 of combineDriveCameraAction,
// which is where the Steam profile's own value came from.
//
// The record layout is unchanged from the Steam build, as a layout from one
// source compile has to be, and was confirmed in the running game.
extern const BuildProfile kGdkProfile_20260722 = {
    "gdk-win64-20260722",
    { 0x6A607D39, 0x02728000, 0x025E3AAD },
    {
        /* camera_look_at_rva             */ 0x00A059C0,
        /* camera_perspective_rva         */ 0x00A05B00,
        /* driving_opening_return_rva     */ 0x004B5177,
        /* driving_look_at_return_rva     */ 0x004B6C70,
        /* driving_perspective_return_rva */ 0x004B6DB5,
    },
};

// Package 1.0.154.0, Content\SnowRunner.exe built 2026-09-24 14:30:56 UTC.
// Carried from gdk-win64-20260722 against a dump of the running image the same
// way, each function and call site a single hit. Startup discovery on this
// image resolves the getter, rays, motion-blur call site, inverse and record
// offsets to the same values, and the drive update is also vtable slot 4 of
// combineDriveCameraAction.
extern const BuildProfile kGdkProfile_20260924 = {
    "gdk-win64-20260924",
    { 0x6AB53420, 0x0272C000, 0x025EB136 },
    {
        /* camera_look_at_rva             */ 0x00A071C0,
        /* camera_perspective_rva         */ 0x00A07300,
        /* driving_opening_return_rva     */ 0x004B51F7,
        /* driving_look_at_return_rva     */ 0x004B6CF0,
        /* driving_perspective_return_rva */ 0x004B6E35,
    },
};

// Package 1.0.155.0, Content\SnowRunner.exe built 2026-10-23 16:06:26 UTC.
// Carried from gdk-win64-20260924 against a dump of the running image the same
// way, each function and call site a single hit at an unchanged address.
// Startup discovery on this image resolves the getter, rays, motion-blur call
// site, inverse and record offsets to the same values, and the drive update is
// also vtable slot 4 of combineDriveCameraAction.
extern const BuildProfile kGdkProfile_20261023 = {
    "gdk-win64-20261023",
    { 0x6ADB8602, 0x0272C000, 0x025EBB4A },
    {
        /* camera_look_at_rva             */ 0x00A071C0,
        /* camera_perspective_rva         */ 0x00A07300,
        /* driving_opening_return_rva     */ 0x004B51F7,
        /* driving_look_at_return_rva     */ 0x004B6CF0,
        /* driving_perspective_return_rva */ 0x004B6E35,
    },
};

}  // namespace sr_ht::builds
