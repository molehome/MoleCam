#pragma once
#include <windows.h>
namespace wcm {
HRESULT AddCamera();     // puts "WinCam Motion" in this user's camera list, and leaves it there
HRESULT RemoveCamera();
}
