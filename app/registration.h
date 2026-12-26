#pragma once
#include <windows.h>
namespace molecam {
HRESULT AddCamera();     // puts "MoleCam" in this user's camera list, and leaves it there
HRESULT RemoveCamera();
}
