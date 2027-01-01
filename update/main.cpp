// Looks for a newer MoleCam on GitHub and installs it. The only part of MoleCam that uses the network.
//
//   MoleCamUpdate check                 is there one?
//   MoleCamUpdate install               fetches it, checks it, and asks Windows for permission to go on
//   MoleCamUpdate apply <folder>        the part that runs as administrator, and has no use for the network
//   MoleCamUpdate uninstall [quiet]     what Settings > Apps runs. It is here because the app may not start other programs. No network either
//
// A release has three files: the setup program, update.txt, which gives its version, size and SHA-256, and update.sig, which signs
// update.txt. Nothing is believed until the signature has been checked against the key in key.h. The download lands where any
// program of yours could change it, so "apply" takes a copy into Program Files, checks that copy again, and runs only that.
#include "update.h"

#include <bcrypt.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winhttp.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "key.h"

using namespace molecam;

namespace {

using Bytes = std::vector<unsigned char>;
constexpr wchar_t kManifest[] = L"update.txt", kSignature[] = L"update.sig", kSetup[] = L"MoleCam-setup.exe";
constexpr size_t kMostManifest = 4096, kSignatureSize = 64;
constexpr unsigned long long kMostSetup = 400ull << 20;
constexpr DWORD kPatience = 20 * 60'000;  // for Setup, which takes about a minute

struct Version {
    unsigned a = 0, b = 0, c = 0;
    auto operator<=>(const Version&) const = default;
};
struct Release { Version version; unsigned long long size = 0; std::array<unsigned char, 32> hash{}; };

struct Handle {
    HANDLE h = INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE x) : h(x) {}
    ~Handle() { if (*this) CloseHandle(h); }
    Handle(const Handle&) = delete;
    explicit operator bool() const { return h && h != INVALID_HANDLE_VALUE; }
};

std::wstring OwnFolder() {
    wchar_t path[1024];
    const DWORD n = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    if (!n || n >= std::size(path)) return {};
    std::wstring s(path, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool ReadVersion(const char* text, Version& v) {
    int used = 0;
    return sscanf_s(text, "%5u.%5u.%5u%n", &v.a, &v.b, &v.c, &used) == 3 && !text[used];
}

int Digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
bool FromHex(const std::string& text, unsigned char* out, size_t size) {
    if (text.size() != size * 2) return false;
    for (size_t i = 0; i < size; ++i) {
        const int a = Digit(text[2 * i]), b = Digit(text[2 * i + 1]);
        if (a < 0 || b < 0) return false;
        out[i] = static_cast<unsigned char>(a * 16 + b);
    }
    return true;
}

// Where releases are, and the key they are signed with.
struct Origin { std::wstring latest, tagged; std::string key; bool plain_http = false; };
Origin Home() {
#ifdef MOLECAM_UPDATE_TEST  // a build for the tests, never shipped: a server on this computer, and a key made for the occasion
    Origin o;
    o.plain_http = true;
    FILE* f = nullptr;
    char where[256] = {}, key[256] = {};
    if (!_wfopen_s(&f, (OwnFolder() + L"\\update-test.txt").c_str(), L"r") && f) {
        fscanf_s(f, "%255s %255s", where, unsigned(sizeof where), key, unsigned(sizeof key));
        fclose(f);
    }
    o.latest = o.tagged = std::wstring(where, where + strlen(where));
    o.key = key;
    return o;
#else
    return {L"https://github.com/molehome/MoleCam/releases/latest/download/", L"https://github.com/molehome/MoleCam/releases/download/", MOLECAM_UPDATE_KEY};
#endif
}

// ---------------------------------------------------------------- Checking

class Hasher {
public:
    Hasher() { ok_ = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &h_, nullptr, 0, nullptr, 0, 0) >= 0; }
    ~Hasher() { if (h_) BCryptDestroyHash(h_); }
    Hasher(const Hasher&) = delete;
    void Add(const unsigned char* p, DWORD n) { ok_ = ok_ && BCryptHashData(h_, const_cast<PUCHAR>(p), n, 0) >= 0; }
    bool Is(const std::array<unsigned char, 32>& want) {
        std::array<unsigned char, 32> got{};
        return ok_ && BCryptFinishHash(h_, got.data(), ULONG(got.size()), 0) >= 0 && got == want;
    }
    bool Finish(std::array<unsigned char, 32>& got) { return ok_ && BCryptFinishHash(h_, got.data(), ULONG(got.size()), 0) >= 0; }

private:
    BCRYPT_HASH_HANDLE h_ = nullptr;
    bool ok_ = false;
};

bool Signed(const Bytes& text, const Bytes& signature) {
    struct { BCRYPT_ECCKEY_BLOB head; unsigned char point[64]; } key{{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32}, {}};
    if (signature.size() != kSignatureSize || !FromHex(Home().key, key.point, sizeof key.point)) return false;
    Hasher hasher;
    hasher.Add(text.data(), DWORD(text.size()));
    std::array<unsigned char, 32> hash{};
    if (!hasher.Finish(hash)) return false;
    BCRYPT_KEY_HANDLE handle = nullptr;
    if (BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &handle, reinterpret_cast<PUCHAR>(&key), sizeof key, 0) < 0) return false;
    const NTSTATUS good = BCryptVerifySignature(handle, nullptr, hash.data(), ULONG(hash.size()), const_cast<PUCHAR>(signature.data()), ULONG(signature.size()), 0);
    BCryptDestroyKey(handle);
    return good == 0;
}

// Exactly the five lines that tools/release/sign.ps1 writes, and nothing else.
bool Understand(const Bytes& text, Release& r) {
    std::vector<std::string> lines(1);
    for (unsigned char c : text) { if (c == '\n') lines.emplace_back(); else lines.back() += char(c); }
    if (lines.size() != 6 || !lines[5].empty() || lines[0] != "MoleCam update 1" || lines[2] != "file MoleCam-setup.exe") return false;
    const auto after = [](const std::string& line, const char* word) { const std::string w = word; return line.starts_with(w) ? line.substr(w.size()) : std::string(); };
    const std::string size = after(lines[3], "size ");
    if (size.empty() || size.size() > 10 || size.find_first_not_of("0123456789") != std::string::npos) return false;
    r.size = std::stoull(size);
    return r.size && r.size <= kMostSetup && ReadVersion(after(lines[1], "version ").c_str(), r.version) && FromHex(after(lines[4], "sha256 "), r.hash.data(), r.hash.size());
}

bool Newer(const Release& r) {
    Version mine;
    return ReadVersion(MOLECAM_VERSION, mine) && r.version > mine;
}

// ---------------------------------------------------------------- Fetching

// Hands over what is at the address, a piece at a time. Returns the server's answer, such as 200 or 404, or 0 for none.
DWORD Fetch(const std::wstring& address, unsigned long long most, const std::function<bool(const unsigned char*, DWORD)>& take) {
    struct Net { HINTERNET h; ~Net() { if (h) WinHttpCloseHandle(h); } };
    wchar_t host[256], path[2048];
    URL_COMPONENTS u{};
    u.dwStructSize = sizeof u;
    u.lpszHostName = host; u.dwHostNameLength = DWORD(std::size(host));
    u.lpszUrlPath = path; u.dwUrlPathLength = DWORD(std::size(path));
    if (!WinHttpCrackUrl(address.c_str(), 0, 0, &u)) return 0;
    const bool secure = u.nScheme == INTERNET_SCHEME_HTTPS;
    if (!secure && !Home().plain_http) return 0;
    const Net session{WinHttpOpen(L"MoleCamUpdate", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.h) return 0;
    WinHttpSetTimeouts(session.h, 15000, 15000, 30000, 30000);
    const Net server{WinHttpConnect(session.h, host, u.nPort, 0)};
    if (!server.h) return 0;
    const Net request{WinHttpOpenRequest(server.h, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0)};
    if (!request.h) return 0;
    DWORD never = WINHTTP_DISABLE_COOKIES;
    WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &never, sizeof never);
    if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(request.h, nullptr)) return 0;
    DWORD answer = 0, size = sizeof answer;
    if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &answer, &size, WINHTTP_NO_HEADER_INDEX)) return 0;
    if (answer != 200) return answer;
    Bytes piece(1 << 16);
    for (unsigned long long all = 0;;) {
        DWORD got = 0;
        if (!WinHttpReadData(request.h, piece.data(), DWORD(piece.size()), &got)) return 0;
        if (!got) return 200;
        if ((all += got) > most || !take(piece.data(), got)) return 0;
    }
}

DWORD FetchSmall(const wchar_t* name, size_t most, Bytes& out) {
    out.clear();
    return Fetch(Home().latest + name, most, [&](const unsigned char* p, DWORD n) { out.insert(out.end(), p, p + n); return true; });
}

int Latest(Release& r, Bytes& text, Bytes& signature) {
    if (Home().key.empty()) return kUpToDate;  // no key yet, so there is nothing that could be trusted
    const DWORD answer = FetchSmall(kManifest, kMostManifest, text);
    // A release that cannot be found is not the same as having the newest: somebody might be hiding it.
    if (answer != 200 || FetchSmall(kSignature, kSignatureSize, signature) != 200) return kNoAnswer;
    if (!Signed(text, signature) || !Understand(text, r)) return kNotGenuine;
    return Newer(r) ? kUpdateFound : kUpToDate;
}

// ---------------------------------------------------------------- Files and people

bool WriteAll(HANDLE file, const unsigned char* p, DWORD n) { DWORD done = 0; return WriteFile(file, p, n, &done, nullptr) && done == n; }

bool Save(const std::wstring& path, const Bytes& data) {
    const Handle f(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    return f && WriteAll(f.h, data.data(), DWORD(data.size()));
}

bool Load(const std::wstring& path, size_t most, Bytes& data) {
    const Handle f(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
    if (!f) return false;
    data.resize(most + 1);
    DWORD got = 0;
    if (!ReadFile(f.h, data.data(), DWORD(data.size()), &got, nullptr) || got > most) return false;
    data.resize(got);
    return true;
}

bool InCall() {
    const HWND app = FindWindowW(kTrayWindow, nullptr);
    DWORD_PTR yes = 0;
    return app && SendMessageTimeoutW(app, kAskInCall, 0, 0, SMTO_ABORTIFHUNG, 3000, &yes) && yes == 1;
}

// What to say when a file of the download that was there a moment ago cannot be opened or started.
int Lost(DWORD error) {
    return error == ERROR_VIRUS_INFECTED || error == ERROR_VIRUS_DELETED || error == ERROR_FILE_NOT_FOUND ? kRemoved : kFailed;
}

int Check() {
    Release r;
    Bytes text, signature;
    const int result = Latest(r, text, signature);
    wchar_t version[32] = L"";
    if (result == kUpdateFound) swprintf_s(version, L"%u.%u.%u", r.version.a, r.version.b, r.version.c);
    if (result == kUpdateFound || result == kUpToDate)
        RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\MoleCam", L"UpdateFound", REG_SZ, version, DWORD((wcslen(version) + 1) * sizeof(wchar_t)));
    return result;
}

// Setup closed MoleCam. This part runs as the person who uses it, so it opens it again, whoever the administrator was and however it went.
int ComeBack(int result, const std::wstring& version) {
    if (FindWindowW(kTrayWindow, nullptr)) return result;  // it was never closed, so it hears the result itself
    if (result != kUpToDate)
        RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\MoleCam", kUpdateFailed, REG_SZ, version.c_str(), DWORD((version.size() + 1) * sizeof(wchar_t)));
    const std::wstring folder = OwnFolder(), app = folder + L"\\MoleCam.exe";
    std::wstring line = L"\"" + app + L"\"";
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    if (CreateProcessW(app.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &start, &process)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return result;
    }
#ifndef MOLECAM_UPDATE_TEST  // nobody is there to close it
    MessageBoxW(nullptr, L"The update did not finish, and MoleCam cannot be opened.\n\nPlease install it again from molecam.fyi. Your settings are still there.",
                L"MoleCam", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
#endif
    return kNotFinished;
}

int Install() {
    if (InCall()) return kInCall;
    Release r;
    Bytes text, signature;
    if (const int result = Latest(r, text, signature); result != kUpdateFound) return result;

    PWSTR base = nullptr;
    std::wstring folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base))) folder = std::wstring(base) + L"\\MoleCam";
    CoTaskMemFree(base);
    if (folder.empty()) return kFailed;
    CreateDirectoryW(folder.c_str(), nullptr);
    folder += L"\\update";
    CreateDirectoryW(folder.c_str(), nullptr);
    const std::wstring setup = folder + L"\\" + kSetup;
    const auto tidy = [&] { for (const wchar_t* name : {kSetup, kManifest, kSignature}) DeleteFileW((folder + L"\\" + name).c_str()); RemoveDirectoryW(folder.c_str()); };
    {
        wchar_t tag[32];
        swprintf_s(tag, L"v%u.%u.%u/", r.version.a, r.version.b, r.version.c);
        const Handle f(CreateFileW(setup.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!f) return kFailed;
        Hasher hasher;
        unsigned long long size = 0;
        const DWORD answer = Fetch(Home().tagged + tag + kSetup, r.size, [&](const unsigned char* p, DWORD n) { hasher.Add(p, n); size += n; return WriteAll(f.h, p, n); });
        if (answer != 200 || size != r.size || !hasher.Is(r.hash)) {
            CloseHandle(f.h);
            const_cast<Handle&>(f).h = nullptr;
            tidy();
            return answer == 200 ? kNotGenuine : kNoAnswer;
        }
    }
    {   // Antivirus may have looked at it by now. If it is gone, do not ask for permission to go on.
        const Handle still(CreateFileW(setup.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
        if (!still) { const int why = Lost(GetLastError()); if (why == kRemoved) { tidy(); return why; } }
    }
    if (!Save(folder + L"\\" + kManifest, text) || !Save(folder + L"\\" + kSignature, signature)) { tidy(); return kFailed; }
    if (InCall()) { tidy(); return kInCall; }

    const std::wstring self = OwnFolder() + L"\\MoleCamUpdate.exe", arguments = L"apply \"" + folder + L"\"";
    SHELLEXECUTEINFOW go{};
    go.cbSize = sizeof go;
    go.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    go.lpVerb = L"runas";
    go.lpFile = self.c_str();
    go.lpParameters = arguments.c_str();
    go.nShow = SW_HIDE;
    int result = kFailed;
    if (!ShellExecuteExW(&go)) {
        if (GetLastError() == ERROR_CANCELLED) result = kNotAllowed;
    } else if (go.hProcess) {
        const Handle process(go.hProcess);
        WaitForSingleObject(process.h, kPatience + 5 * 60'000);
        DWORD code = kFailed;
        if (GetExitCodeProcess(process.h, &code) && code <= kUpdateFound) result = int(code);
        tidy();
        wchar_t version[32];
        swprintf_s(version, L"%u.%u.%u", r.version.a, r.version.b, r.version.c);
        return ComeBack(result, version);
    }
    tidy();
    return result;
}

// Windows will not replace a program while it runs, but lets it be renamed. So the one that is running, twice by now, moves aside, and leaves a copy in
// its place for Setup to replace. Then both can stay until Setup is done. All of it is in Program Files, where only an administrator can write.
bool StepAside(const std::wstring& own, const std::wstring& folder) {
    const std::wstring self = own + L"\\MoleCamUpdate.exe", copy = folder + L"\\copy.exe", old = folder + L"\\old.exe";
    if (!CopyFileW(self.c_str(), copy.c_str(), FALSE)) return false;
    if (MoveFileExW(self.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        if (MoveFileExW(copy.c_str(), self.c_str(), 0)) {
            MoveFileExW(old.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
            return true;
        }
        MoveFileExW(old.c_str(), self.c_str(), 0);
    }
    DeleteFileW(copy.c_str());
    return false;
}

// As administrator. The folder belongs to the person, so nothing in it can be trusted until it has been checked here.
int Apply(const std::wstring& from) {
    Bytes text, signature;
    Release r;
    if (!Load(from + L"\\" + kManifest, kMostManifest, text) || !Load(from + L"\\" + kSignature, kSignatureSize, signature)) return kFailed;
    if (!Signed(text, signature) || !Understand(text, r) || !Newer(r)) return kNotGenuine;  // an older one is refused too: it may have known holes

    const std::wstring own = OwnFolder(), folder = own + L"\\update", setup = folder + L"\\" + kSetup;
    if (own.empty()) return kFailed;
    CreateDirectoryW(folder.c_str(), nullptr);
    DeleteFileW(setup.c_str());
    {
        const Handle in(CreateFileW((from + L"\\" + kSetup).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
        if (!in) return Lost(GetLastError());
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(in.h, &size) || static_cast<unsigned long long>(size.QuadPart) != r.size) return kNotGenuine;
        // Nobody else can open the copy until it has proved itself. If it does not, it is gone as soon as it is closed.
        const Handle out(CreateFileW(setup.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!out) return kFailed;
        Hasher hasher;
        Bytes piece(1 << 20);
        unsigned long long all = 0;
        bool ok = true;
        for (DWORD got = 0; ok && all < r.size; all += got) {
            ok = ReadFile(in.h, piece.data(), DWORD(std::min<unsigned long long>(piece.size(), r.size - all)), &got, nullptr) && got && WriteAll(out.h, piece.data(), got);
            if (ok) hasher.Add(piece.data(), got);
        }
        if (!ok || !hasher.Is(r.hash)) {
            FILE_DISPOSITION_INFO drop{TRUE};
            SetFileInformationByHandle(out.h, FileDispositionInfo, &drop, sizeof drop);
            return ok ? kNotGenuine : kFailed;
        }
    }
    if (InCall()) { DeleteFileW(setup.c_str()); return kInCall; }

    if (!StepAside(own, folder)) { DeleteFileW(setup.c_str()); return kFailed; }

    // /WATCHED: ComeBack opens MoleCam again, so Setup need not. See installer/molecam.iss.
    std::wstring line = L"\"" + setup + L"\" /SILENT /SUPPRESSMSGBOXES /NORESTART /WATCHED";
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(setup.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &start, &process)) { const int why = Lost(GetLastError()); DeleteFileW(setup.c_str()); return why; }
    CloseHandle(process.hThread);
    DWORD code = 1;
    const bool done = WaitForSingleObject(process.hProcess, kPatience) == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &code) && code == 0;
    CloseHandle(process.hProcess);
    if (!DeleteFileW(setup.c_str())) MoveFileExW(setup.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    return done ? kUpToDate : kNotFinished;
}

struct Leaving {
    HANDLE uninstaller = nullptr;  // the program that was started. It hands over to a copy of itself, so its end is not the end
    int nothing = 0;               // how many looks in a row found no uninstaller
    int patience = 20;
};

// Starts MoleCam as this person, to take away its camera, settings and log. See kLeave in update.h.
void Forget() {
    const std::wstring folder = OwnFolder(), app = folder + L"\\MoleCam.exe";
    std::wstring line = L"\"" + app + L"\" --forget";
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    if (folder.empty() || !CreateProcessW(app.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process)) return;
    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, 15000);
    CloseHandle(process.hProcess);
}

LRESULT CALLBACK HandleLeaving(HWND window, UINT message, WPARAM w, LPARAM l) {
    auto* const state = reinterpret_cast<Leaving*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
        case kLeave:
            KillTimer(window, 1);
            Forget();
            DestroyWindow(window);
            return 0;
        case WM_TIMER: {
            // It may be waiting for an answer to "Remove MoleCam?", for as long as that takes. If it has gone without a word, the answer was no.
            bool there = state->uninstaller && WaitForSingleObject(state->uninstaller, 0) == WAIT_TIMEOUT;
            if (const HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, kUninstalling)) { there = true; CloseHandle(mutex); }
            else if (GetLastError() == ERROR_ACCESS_DENIED) there = true;  // it belongs to the administrator
            state->nothing = there ? 0 : state->nothing + 1;
            if (state->nothing > state->patience) DestroyWindow(window);
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

// Asks Windows for permission, runs the uninstaller as administrator, and stays here as this person until it says kLeave.
int Uninstall(bool quiet, bool started_already) {
    const std::wstring folder = OwnFolder(), program = folder + L"\\unins000.exe";
    if (folder.empty()) return kFailed;
    WNDCLASSW type{};
    type.lpfnWndProc = HandleLeaving;
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = kLeavingWindow;
    RegisterClassW(&type);
    const HWND window = CreateWindowW(kLeavingWindow, L"MoleCam", 0, 0, 0, 0, 0, nullptr, nullptr, type.hInstance, nullptr);
    if (!window) return kFailed;
    Leaving state;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state));
    if (started_already) {
        state.patience = 120;
    } else {
        SHELLEXECUTEINFOW go{};
        go.cbSize = sizeof go;
        go.fMask = SEE_MASK_NOCLOSEPROCESS;
        go.lpVerb = L"runas";
        go.lpFile = program.c_str();
        go.lpParameters = quiet ? L"/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" : L"";
        go.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&go)) return GetLastError() == ERROR_CANCELLED ? kNotAllowed : kFailed;
        state.uninstaller = go.hProcess;
    }
    SetTimer(window, 1, 500, nullptr);
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) DispatchMessageW(&message);
    if (state.uninstaller) CloseHandle(state.uninstaller);
    return kUpToDate;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    int count = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &count);
    const std::wstring what = args && count > 1 ? args[1] : L"";
    if (what == L"check" && count == 2) return Check();
    if (what == L"install" && count == 2) { (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); return Install(); }
    if (what == L"apply" && count == 3) return Apply(args[2]);
#ifdef MOLECAM_UPDATE_TEST
    if (what == L"back" && count == 4) return ComeBack(_wtoi(args[2]), args[3]);  // the tests cannot type another person's password
#endif
    if (what == L"uninstall") {
        const std::wstring how = count > 2 ? args[2] : L"";
#ifdef MOLECAM_UPDATE_TEST
        if (how == L"started") return Uninstall(true, true);  // the tests cannot answer Windows' question, so they start the uninstaller themselves
#endif
        (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        return Uninstall(how == L"quiet", false);
    }
    return kFailed;
}
