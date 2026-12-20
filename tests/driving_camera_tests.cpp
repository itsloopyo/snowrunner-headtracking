// SPDX-License-Identifier: MIT
// Copyright (c) 2026 itsloopyo

#include "driving_camera.h"

#include "builds/build_profile.h"
#include "camera_fov.h"
#include "test_support.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using sr_ht::CheckDrivingCamera;
using sr_ht::builds::BuildProfile;
using sr_ht::builds::OffsetTable;
using sr_test::Check;

namespace sr_ht::builds {
extern const BuildProfile kSteamProfile_20260722;
extern const BuildProfile kSteamProfile_20260924;
extern const BuildProfile kSteamProfile_20261023;
extern const BuildProfile kGdkProfile_20260722;
extern const BuildProfile kGdkProfile_20260924;
extern const BuildProfile kGdkProfile_20261023;
}  // namespace sr_ht::builds

namespace {

const std::uint8_t kLookAtHead[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18,
    0x57, 0x48, 0x83, 0xEC, 0x40, 0xF3, 0x41, 0x0F, 0x10, 0x00, 0x48, 0x8B, 0xEA, 0xF3, 0x0F,
    0x5C, 0x02, 0xF3, 0x41, 0x0F, 0x10, 0x48, 0x04, 0x48, 0x8B, 0xF9, 0xF3, 0x0F, 0x5C};
const std::uint8_t kPerspectiveHead[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x0F, 0x57, 0xC0,
    0x48, 0x8B, 0xF9, 0x0F, 0x2F, 0xC8, 0x76, 0x08, 0xF3, 0x0F, 0x11, 0x89, 0x08, 0x01, 0x00, 0x00,
    0x0F, 0x2F, 0xD0, 0x76, 0x08, 0xF3, 0x0F, 0x11, 0x91, 0x0C, 0x01, 0x00, 0x00, 0x0F, 0x2F, 0xD8};

constexpr OffsetTable kOffsets = {0x400, 0x500, 0x0C5, 0x105, 0x145};

void PutCall(std::vector<std::uint8_t>& image, unsigned return_rva, unsigned callee) {
    image[return_rva - 5] = 0xE8;
    const std::int32_t displacement = static_cast<std::int32_t>(callee) - static_cast<std::int32_t>(return_rva);
    std::memcpy(image.data() + return_rva - 4, &displacement, sizeof(displacement));
}

std::vector<std::uint8_t> MakeImage() {
    std::vector<std::uint8_t> image(0x600, 0xCC);
    std::memcpy(image.data() + kOffsets.camera_look_at_rva, kLookAtHead, sizeof(kLookAtHead));
    std::memcpy(image.data() + kOffsets.camera_perspective_rva, kPerspectiveHead, sizeof(kPerspectiveHead));
    PutCall(image, kOffsets.driving_opening_return_rva, kOffsets.camera_perspective_rva);
    PutCall(image, kOffsets.driving_look_at_return_rva, kOffsets.camera_look_at_rva);
    PutCall(image, kOffsets.driving_perspective_return_rva, kOffsets.camera_perspective_rva);
    return image;
}

bool Refused(const std::vector<std::uint8_t>& image, const OffsetTable& offsets) {
    std::string error;
    return !CheckDrivingCamera(image.data(), image.size(), offsets, error) && !error.empty();
}

void AcceptsTheShippedShape() {
    const auto image = MakeImage();
    std::string error;
    Check(CheckDrivingCamera(image.data(), image.size(), kOffsets, error), "the shape every profiled build ships");
}

void RefusesAnyOtherByte() {
    struct Range { unsigned begin; std::size_t count; };
    const Range ranges[] = {{kOffsets.camera_look_at_rva, sizeof(kLookAtHead)},
                            {kOffsets.camera_perspective_rva, sizeof(kPerspectiveHead)},
                            {kOffsets.driving_opening_return_rva - 5, 5},
                            {kOffsets.driving_look_at_return_rva - 5, 5},
                            {kOffsets.driving_perspective_return_rva - 5, 5}};
    bool all = true;
    for (const Range& range : ranges) {
        for (std::size_t i = 0; i < range.count; ++i) {
            auto image = MakeImage();
            image[range.begin + i] ^= 0x01;
            all = all && Refused(image, kOffsets);
        }
    }
    Check(all, "a change to any checked byte is refused with a reason");
}

void RefusesAddressesOutsideTheImage() {
    const auto image = MakeImage();
    bool all = true;
    for (unsigned OffsetTable::* const field :
         {&OffsetTable::camera_look_at_rva, &OffsetTable::camera_perspective_rva,
          &OffsetTable::driving_opening_return_rva, &OffsetTable::driving_look_at_return_rva,
          &OffsetTable::driving_perspective_return_rva}) {
        for (const unsigned rva : {0u, 4u, 0x5FFu, 0x601u, 0xFFFFFFFFu}) {
            OffsetTable offsets = kOffsets;
            offsets.*field = rva;
            all = all && Refused(image, offsets);
        }
    }
    Check(all, "an address off either end of the image is refused, not read");
}

// The driving camera's two calls swapped round would pose nothing and put Fov on
// a LookAt, so each has to reach its own setter.
void RefusesACallToTheOtherSetter() {
    const auto image = MakeImage();
    OffsetTable offsets = kOffsets;
    offsets.driving_look_at_return_rva = kOffsets.driving_perspective_return_rva;
    offsets.driving_perspective_return_rva = kOffsets.driving_look_at_return_rva;
    Check(Refused(image, offsets), "each call has to reach its own setter");
}

// A camera record and the game's two setters as its code writes them: LookAt
// writes the view alone, and an angle or aspect of 0 or less keeps the old one.
struct Record {
    alignas(16) std::uint8_t bytes[sr_ht::kCameraRecordBytes] = {};
    float At(std::size_t offset) const {
        float value = 0.0f;
        std::memcpy(&value, bytes + offset, sizeof(value));
        return value;
    }
    float Forward(int axis) const { return At((axis * 4 + 2) * sizeof(float)); }
    float Vertical() const { return At(sr_ht::kCameraVerticalFov); }
    bool operator==(const Record& other) const { return std::memcmp(bytes, other.bytes, sizeof(bytes)) == 0; }
};

void Normalize(float v[3]) {
    const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    for (int i = 0; i < 3; ++i) v[i] /= length;
}

void Cross(const float a[3], const float b[3], float out[3]) {
    for (int i = 0; i < 3; ++i) {
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        out[i] = a[j] * b[k] - a[k] * b[j];
    }
}

void* __fastcall GameLookAt(void* camera, const float* eye, const float* target, const float* up) {
    float axes[3][3];
    for (int i = 0; i < 3; ++i) axes[2][i] = target[i] - eye[i];
    Normalize(axes[2]);
    Cross(up, axes[2], axes[0]);
    Normalize(axes[0]);
    Cross(axes[2], axes[0], axes[1]);
    float view[16] = {};
    view[15] = 1.0f;
    for (int axis = 0; axis < 3; ++axis) {
        for (int row = 0; row < 3; ++row) {
            view[row * 4 + axis] = axes[axis][row];
            view[12 + axis] -= eye[row] * axes[axis][row];
        }
    }
    std::memcpy(camera, view, sizeof(view));
    return camera;
}

void* __fastcall GamePerspective(void* camera, float vertical_fov, float aspect, float, float, int, const void*) {
    auto* const bytes = static_cast<std::uint8_t*>(camera);
    if (vertical_fov > 0.0f) std::memcpy(bytes + sr_ht::kCameraVerticalFov, &vertical_fov, sizeof(vertical_fov));
    if (aspect > 0.0f) std::memcpy(bytes + sr_ht::kCameraAspect, &aspect, sizeof(aspect));
    return camera;
}

sr_ht::HeadPose g_pose;
bool g_tracking = true;
bool TestPose(sr_ht::HeadPose& pose, bool& world_yaw) {
    pose = g_pose;
    world_yaw = true;
    return g_tracking;
}

constexpr std::uintptr_t kOpening = 1, kLookAt = 2, kPerspective = 3, kAnotherCaller = 4;
constexpr float kEye[3] = {-805.0f, 43.5f, -783.0f};
constexpr float kTarget[3] = {-805.0f, 40.5f, -775.0f};
constexpr float kUp[3] = {0.0f, 1.0f, 0.0f};
constexpr float kAspect = 16.0f / 9.0f;
constexpr float kGameFov = 1.1f;

sr_ht::DrivingCamera MakeCamera(float fov_degrees) {
    sr_ht::DrivingCamera camera;
    camera.original_look_at = &GameLookAt;
    camera.original_perspective = &GamePerspective;
    camera.Configure({kOpening, kLookAt, kPerspective}, fov_degrees, &TestPose);
    return camera;
}

Record NewRecord() {
    Record record;
    GamePerspective(record.bytes, 0.7f, kAspect, 0.1f, 1000.0f, 0, nullptr);
    return record;
}

Record CleanFrame() {
    Record record = NewRecord();
    GameLookAt(record.bytes, kEye, kTarget, kUp);
    GamePerspective(record.bytes, kGameFov, -1.0f, 0.1f, 1000.0f, 0, nullptr);
    return record;
}

void Open(sr_ht::DrivingCamera& camera, Record& record) {
    camera.Perspective(kOpening, record.bytes, -1.0f, -1.0f, -1.0f, -1.0f, 0, nullptr);
}

void Drive(sr_ht::DrivingCamera& camera, Record& record) {
    camera.LookAt(kLookAt, record.bytes, kEye, kTarget, kUp);
    camera.Perspective(kPerspective, record.bytes, kGameFov, -1.0f, 0.1f, 1000.0f, 0, nullptr);
}

sr_ht::HeadPose TurnedHead() {
    sr_ht::HeadPose pose;
    pose.yaw = 40.0f;
    pose.lean_x = 0.2f;
    return pose;
}

// The mod used to pose copies, and whatever read the game's own camera (flares,
// motion blur's history) was drawn from where the head was not.
void TheGamesOwnCameraHoldsTheTrackedView() {
    g_pose = TurnedHead();
    g_tracking = true;
    sr_ht::DrivingCamera camera = MakeCamera(0.0f);
    Record record = NewRecord();
    Drive(camera, record);
    const float heading = std::atan2(record.Forward(0), record.Forward(2)) * sr_ht::kRadiansToDegrees;
    Check(std::fabs(heading - 40.0f) < 0.01f, "the camera the game draws from is turned by the head");
    Check(record.Vertical() == kGameFov, "and keeps the game's field of view with Fov off");
}

void OtherCallersAreLeftAlone() {
    g_pose = TurnedHead();
    g_tracking = true;
    sr_ht::DrivingCamera camera = MakeCamera(120.0f);
    Record record = NewRecord();
    for (const std::uintptr_t caller : {kAnotherCaller, kOpening, kPerspective}) {
        camera.LookAt(caller, record.bytes, kEye, kTarget, kUp);
    }
    for (const std::uintptr_t caller : {kAnotherCaller, kLookAt}) {
        camera.Perspective(caller, record.bytes, kGameFov, -1.0f, 0.1f, 1000.0f, 0, nullptr);
    }
    Check(record == CleanFrame(), "a map, garage or menu view takes neither the pose nor Fov");
}

void TrackingOffIsTheGamesView() {
    g_pose = TurnedHead();
    sr_ht::DrivingCamera camera = MakeCamera(0.0f);
    Record record = NewRecord();
    g_tracking = true;
    Drive(camera, record);
    g_tracking = false;
    Open(camera, record);
    Drive(camera, record);
    Check(record == CleanFrame(), "turning tracking off with the head turned gives back the game's exact camera");
}

void FovIsDrawnWithTrackingOff() {
    g_tracking = false;
    for (const float aspect : {-1.0f, 32.0f / 9.0f}) {
        sr_ht::DrivingCamera camera = MakeCamera(100.0f);
        Record record = NewRecord();
        camera.LookAt(kLookAt, record.bytes, kEye, kTarget, kUp);
        camera.Perspective(kPerspective, record.bytes, kGameFov, aspect, 0.1f, 1000.0f, 0, nullptr);
        const float shape = aspect > 0.0f ? aspect : kAspect;
        const float across = sr_ht::HorizontalFov(record.Vertical(), shape) * sr_ht::kRadiansToDegrees;
        Check(std::fabs(across - 100.0f) < 0.001f, "Fov spans the width whether the call or the camera holds the aspect");
    }
}

// The cabin view reads the camera it wrote last frame and turns itself by what
// it finds there. Anything of ours left in it feeds back into the game's camera.
void TheDrivingCameraReadsItsOwnViewBack() {
    g_pose = TurnedHead();
    g_tracking = true;
    sr_ht::DrivingCamera camera = MakeCamera(120.0f);
    Record record = NewRecord();
    bool tracked = true, clean = true;
    for (int frame = 0; frame < 3; ++frame) {
        Drive(camera, record);
        const float heading = std::atan2(record.Forward(0), record.Forward(2)) * sr_ht::kRadiansToDegrees;
        tracked = tracked && std::fabs(heading - 40.0f) < 0.01f;
        Open(camera, record);
        clean = clean && record == CleanFrame();
    }
    Check(tracked, "every frame is drawn from the tracked view");
    Check(clean, "and the game reads back the view and field of view it set itself");
}

void AViewSetSinceIsNotPutBack() {
    g_pose = TurnedHead();
    g_tracking = true;
    sr_ht::DrivingCamera camera = MakeCamera(120.0f);
    Record record = NewRecord();
    Drive(camera, record);
    const float map_eye[3] = {-4.0f, 1.8f, -2.9f}, map_target[3] = {0.0f, 0.0f, 0.0f};
    camera.LookAt(kAnotherCaller, record.bytes, map_eye, map_target, kUp);
    camera.Perspective(kAnotherCaller, record.bytes, 0.785f, -1.0f, 0.01f, 100.0f, 0, nullptr);
    const Record map = record;
    Open(camera, record);
    Check(record == map, "a view set by the map stays the map's");
    Open(camera, record);
    Check(record == map, "and nothing is put back later");
}

// The opening and the final call both reach the perspective setter. Swapped, the
// view would be put back just before the frame is drawn.
void RefusesTheOpeningAndFinalCallsSwapped() {
    const auto image = MakeImage();
    OffsetTable offsets = kOffsets;
    offsets.driving_opening_return_rva = kOffsets.driving_perspective_return_rva;
    offsets.driving_perspective_return_rva = kOffsets.driving_opening_return_rva;
    Check(Refused(image, offsets), "the calls have to come in the order the driving camera makes them");
}

int CheckInstalledImage(const char* path) {
    std::ifstream stream(path, std::ios::binary);
    const std::vector<std::uint8_t> mapped{std::istreambuf_iterator<char>(stream), {}};
    if (!Check(mapped.size() >= 0x1000, "read the mapped image")) return sr_test::Summary("driving camera");
    std::uint32_t pe = 0, stamp = 0;
    std::memcpy(&pe, mapped.data() + 0x3C, sizeof(pe));
    if (!Check(pe < mapped.size() - 0x100, "mapped PE header is bounded")) return sr_test::Summary("driving camera");
    std::memcpy(&stamp, mapped.data() + pe + 8, sizeof(stamp));
    for (const BuildProfile* profile :
         {&sr_ht::builds::kSteamProfile_20260722, &sr_ht::builds::kSteamProfile_20260924,
          &sr_ht::builds::kSteamProfile_20261023, &sr_ht::builds::kGdkProfile_20260722,
          &sr_ht::builds::kGdkProfile_20260924, &sr_ht::builds::kGdkProfile_20261023}) {
        if (profile->Fingerprint.TimeDateStamp != stamp) continue;
        std::string error;
        const bool ok = CheckDrivingCamera(mapped.data(), mapped.size(), profile->Offsets, error);
        std::printf("  %s %s\n", profile->Name, error.c_str());
        Check(ok, "the build's profile names the driving camera's calls");
        return sr_test::Summary("driving camera");
    }
    Check(false, "the image matches a profile");
    return sr_test::Summary("driving camera");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2) return CheckInstalledImage(argv[1]);
    AcceptsTheShippedShape();
    RefusesAnyOtherByte();
    RefusesAddressesOutsideTheImage();
    RefusesACallToTheOtherSetter();
    RefusesTheOpeningAndFinalCallsSwapped();
    TheGamesOwnCameraHoldsTheTrackedView();
    OtherCallersAreLeftAlone();
    TrackingOffIsTheGamesView();
    FovIsDrawnWithTrackingOff();
    TheDrivingCameraReadsItsOwnViewBack();
    AViewSetSinceIsNotPutBack();
    return sr_test::Summary("driving camera");
}
