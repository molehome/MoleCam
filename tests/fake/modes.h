#pragma once
#include <mfapi.h>

#include <vector>

#include "control.h"
namespace molecam {
struct Mode { GUID format; UINT32 width, height; };
inline std::vector<Mode> Modes() {
    switch (fake::Setting(L"Shape")) {
        case fake::OnlyYuy2: return {{MFVideoFormat_YUY2, 640, 480}, {MFVideoFormat_YUY2, 1280, 720}};
        case fake::FourByThree: return {{MFVideoFormat_NV12, 1024, 768}};
        case fake::Person: return {{MFVideoFormat_NV12, 1280, 720}};
        // The best mode is not the first, as is common.
        default: return {{MFVideoFormat_NV12, 640, 360}, {MFVideoFormat_YUY2, 1920, 1080}, {MFVideoFormat_NV12, 1920, 1080}, {MFVideoFormat_NV12, 3840, 2160}};
    }
}
}  // namespace molecam
