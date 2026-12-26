// How the tests steer the fake webcam: numbers under HKLM\Software\WinCamMotionTest.
#pragma once
#include <windows.h>
namespace wcm::fake {
enum Fault : DWORD { None = 0, Frozen = 1, Refuses = 2 };
enum Shape : DWORD { Ordinary = 0, OnlyYuy2 = 1, FourByThree = 2, Person = 3 };
inline DWORD Setting(const wchar_t* name) {
    DWORD value = 0, size = sizeof value;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"Software\\WinCamMotionTest", name, RRF_RT_REG_DWORD, nullptr, &value, &size);
    return value;
}
}  // namespace wcm::fake
