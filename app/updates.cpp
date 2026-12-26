#include "updates.h"

#include <cstdio>
#include <thread>

#include "log.h"
#include "update.h"

namespace molecam {
namespace {

constexpr wchar_t kSettings[] = L"Software\\MoleCam", kWhen[] = L"UpdateLooked";
constexpr unsigned long long kHour = 36'000'000'000;

unsigned long long Now() {
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    return (static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime;
}

}  // namespace

bool Updates::Start(HWND window, UINT message, Ask ask) {
    if (busy_) return false;
    wchar_t path[1024];
    const DWORD n = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    if (!n || n >= std::size(path)) return false;
    const std::wstring folder = std::wstring(path, n).substr(0, std::wstring(path, n).find_last_of(L'\\')), file = folder + L"\\MoleCamUpdate.exe";
    std::wstring line = L"\"" + file + (ask == kInstall ? L"\" install" : L"\" check");
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(file.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &start, &process)) {
        Log(L"The updater could not be started: %lu", GetLastError());
        return false;
    }
    if (ask == kInstall) AllowSetForegroundWindow(process.dwProcessId);  // or Windows' question might open behind other windows
    CloseHandle(process.hThread);
    busy_ = true;
    std::thread([window, message, ask, handle = process.hProcess] {
        DWORD code = kFailed;
        WaitForSingleObject(handle, INFINITE);
        GetExitCodeProcess(handle, &code);
        CloseHandle(handle);
        PostMessageW(window, message, code, ask);
    }).detach();
    return true;
}

bool Updates::Due() {
    unsigned long long last = 0;
    DWORD size = sizeof last;
    RegGetValueW(HKEY_CURRENT_USER, kSettings, kWhen, RRF_RT_REG_QWORD, nullptr, &last, &size);
    const unsigned long long now = Now();
    return last > now || now - last > 24 * kHour;  // the clock may have been put back
}

void Updates::Looked(bool answered) {
    const unsigned long long when = Now() - (answered ? 0 : 20 * kHour);
    RegSetKeyValueW(HKEY_CURRENT_USER, kSettings, kWhen, REG_QWORD, &when, sizeof when);
}

std::wstring Updates::Found() {
    wchar_t text[32];
    DWORD size = sizeof text;
    if (RegGetValueW(HKEY_CURRENT_USER, kSettings, L"UpdateFound", RRF_RT_REG_SZ, nullptr, text, &size) != ERROR_SUCCESS) return {};
    unsigned a, b, c, x, y, z;
    if (swscanf_s(text, L"%5u.%5u.%5u", &a, &b, &c) != 3 || sscanf_s(MOLECAM_VERSION, "%u.%u.%u", &x, &y, &z) != 3) return {};
    if (a != x ? a < x : b != y ? b < y : c <= z) return {};  // it has been installed since
    return std::to_wstring(a) + L"." + std::to_wstring(b) + L"." + std::to_wstring(c);
}

}  // namespace molecam
