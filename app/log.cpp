#include "log.h"

#include <windows.h>
#include <shlobj.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

namespace molecam {

void Log(const wchar_t* format, ...) {
    static std::mutex lock;
    std::lock_guard hold(lock);
    static const std::wstring path = [] {
        PWSTR base = nullptr;
        std::wstring p;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base))) p = std::wstring(base) + L"\\MoleCam";
        CoTaskMemFree(base);
        if (p.empty()) return p;
        CreateDirectoryW(p.c_str(), nullptr);
        p += L"\\log.txt";
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &info) && info.nFileSizeLow > 512 * 1024)
            MoveFileExW(p.c_str(), (p + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);
        return p;
    }();
    if (path.empty()) return;
    FILE* file = _wfsopen(path.c_str(), L"a, ccs=UTF-8", _SH_DENYNO);
    if (!file) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fwprintf(file, L"%04d-%02d-%02d %02d:%02d:%02d  ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    va_list args;
    va_start(args, format);
    vfwprintf(file, format, args);
    va_end(args);
    fputws(L"\n", file);
    fclose(file);
}

}  // namespace molecam
