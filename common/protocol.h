// What travels from the tray app to the camera DLL: a header, then `payload` bytes of tightly packed NV12.
#pragma once
#include <cstddef>
#include <cstdint>

namespace molecam {

inline constexpr wchar_t kPipeName[] = L"\\\\.\\pipe\\MoleCam.Frames.v1";
inline constexpr uint32_t kMagic = 0x4D434D57;  // "WMCM"
inline constexpr uint16_t kVersion = 1;
inline constexpr uint32_t kMaxWidth = 3840, kMaxHeight = 2160;

enum class Kind : uint16_t { Frame = 1, Status = 2 };

// Why there is no live picture. Sent as numbers, so only ever add to the end.
enum class Status : uint32_t { Live = 0, Starting, NoApp, NoCamera, CameraBusy, CameraBlocked, Paused, CameraError, NoBlur };

struct Header {
    uint32_t magic = kMagic;
    uint16_t version = kVersion;
    Kind kind = Kind::Status;
    uint32_t width = 0, height = 0;
    uint32_t payload = 0;
    Status status = Status::Live;
    uint64_t sequence = 0;
};
static_assert(sizeof(Header) == 32);

constexpr size_t Nv12Size(uint32_t w, uint32_t h) { return size_t{w} * h * 3 / 2; }

constexpr bool ValidSize(uint32_t w, uint32_t h) {
    return w >= 16 && h >= 16 && w <= kMaxWidth && h <= kMaxHeight && w % 2 == 0 && h % 2 == 0;
}

// The DLL runs inside a Windows service, so nothing in a header is trusted until this says yes.
constexpr bool Valid(const Header& h) {
    if (h.magic != kMagic || h.version != kVersion) return false;
    if (h.kind == Kind::Status) return h.payload == 0 && h.status <= Status::NoBlur;
    return h.kind == Kind::Frame && ValidSize(h.width, h.height) && h.payload == Nv12Size(h.width, h.height);
}

}  // namespace molecam
