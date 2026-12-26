// The sizes and formats the camera offers. The first is the default.
#pragma once
#include <mfapi.h>

#include <vector>

namespace molecam {
struct Mode { GUID format; UINT32 width, height; };
inline std::vector<Mode> Modes() {
    std::vector<Mode> all;
    for (const GUID& f : {MFVideoFormat_NV12, MFVideoFormat_YUY2})
        for (const auto& [w, h] : {std::pair{1920u, 1080u}, {1280u, 720u}, {640u, 480u}, {640u, 360u}}) all.push_back({f, w, h});
    return all;
}
}  // namespace molecam
