// Where pictures come from: the real webcam, or a test pattern.
#pragma once
#include <windows.h>

#include <memory>
#include <string>
#include <vector>

#include "image.h"

namespace molecam {

struct CameraInfo {
    std::wstring name, id;
    bool is_virtual = false;
};

std::vector<CameraInfo> ListCameras();  // never includes our own

class PictureSource {
public:
    virtual ~PictureSource() = default;
    virtual Status Open() = 0;                                // Live if it worked, otherwise why not
    virtual Status Next(Frame& frame, HANDLE interrupt) = 0;  // Live with a picture; Starting if interrupted
};

std::unique_ptr<PictureSource> MakeWebcam(const std::wstring& id, bool share);  // an empty id means the first real one
std::unique_ptr<PictureSource> MakePattern();

}  // namespace molecam
