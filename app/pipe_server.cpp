#include "pipe_server.h"

#include <aclapi.h>
#include <sddl.h>

#include <memory>
#include <string>
#include <vector>

#include "log.h"

namespace molecam {
namespace {

// Only the accounts that Windows' camera services run as may connect. Not even this person's own programs: they would get the picture,
// and turn the webcam on, without asking Windows for the camera. An owner could otherwise change these rules, so "OW" is refused too.
HRESULT Descriptor(PSECURITY_DESCRIPTOR* out, bool for_tests) {
    if (!for_tests)
        return ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(D;;GA;;;OW)(A;;GR;;;LS)(A;;GR;;;SY)", SDDL_REVISION_1, out, nullptr)
                   ? S_OK : HRESULT_FROM_WIN32(GetLastError());
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return HRESULT_FROM_WIN32(GetLastError());
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    std::vector<BYTE> user(size);
    const BOOL ok = GetTokenInformation(token, TokenUser, user.data(), size, &size);
    CloseHandle(token);
    LPWSTR sid = nullptr;
    if (!ok || !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid, &sid))
        return HRESULT_FROM_WIN32(GetLastError());
    const std::wstring text = L"D:P(A;;GA;;;" + std::wstring(sid) + L")(A;;GR;;;LS)(A;;GR;;;SY)";
    LocalFree(sid);
    return ConvertStringSecurityDescriptorToSecurityDescriptorW(text.c_str(), SDDL_REVISION_1, out, nullptr)
               ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}

// The camera DLL checks that it is this program at the other end of the pipe. Windows' services cannot look at a person's
// programs unless allowed to, so let them see this one's name and no more.
HRESULT LetServicesIdentifyUs() {
    PSECURITY_DESCRIPTOR now = nullptr;
    PACL old = nullptr, both = nullptr;
    DWORD e = GetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &old, nullptr, &now);
    if (!e) {
        BYTE service[SECURITY_MAX_SID_SIZE], system[SECURITY_MAX_SID_SIZE];
        DWORD a = sizeof service, b = sizeof system;
        if (!CreateWellKnownSid(WinLocalServiceSid, nullptr, service, &a) || !CreateWellKnownSid(WinLocalSystemSid, nullptr, system, &b)) {
            e = GetLastError();
        } else {
            EXPLICIT_ACCESSW allow[2]{};
            PSID who[] = {service, system};
            for (int i = 0; i < 2; ++i) {
                allow[i].grfAccessPermissions = PROCESS_QUERY_LIMITED_INFORMATION;
                allow[i].grfAccessMode = GRANT_ACCESS;
                BuildTrusteeWithSidW(&allow[i].Trustee, who[i]);
            }
            e = SetEntriesInAclW(2, allow, old, &both);
            if (!e) e = SetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, both, nullptr);
        }
    }
    LocalFree(both);
    LocalFree(now);
    return HRESULT_FROM_WIN32(e);
}

}  // namespace

PipeServer::~PipeServer() {
    if (pipe_ != INVALID_HANDLE_VALUE) CloseHandle(pipe_);
    if (io_) CloseHandle(io_);
}

HRESULT PipeServer::Open(bool for_tests) {
    io_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!io_) return HRESULT_FROM_WIN32(GetLastError());
    SECURITY_ATTRIBUTES access{sizeof access, nullptr, FALSE};
    HRESULT hr = LetServicesIdentifyUs();
    if (FAILED(hr)) return hr;
    hr = Descriptor(&access.lpSecurityDescriptor, for_tests);
    if (FAILED(hr)) return hr;
    pipe_ = CreateNamedPipeW(kPipeName, PIPE_ACCESS_OUTBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                             PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                             1, 1 << 20, 0, 0, &access);
    const DWORD error = GetLastError();
    LocalFree(access.lpSecurityDescriptor);
    return pipe_ == INVALID_HANDLE_VALUE ? HRESULT_FROM_WIN32(error) : S_OK;
}

bool PipeServer::Finish(OVERLAPPED& o, DWORD& done, DWORD timeout) {
    HANDLE either[] = {stop_, io_};
    if (WaitForMultipleObjects(2, either, FALSE, timeout) != WAIT_OBJECT_0 + 1) {
        CancelIoEx(pipe_, &o);
        GetOverlappedResult(pipe_, &o, &done, TRUE);
        return false;
    }
    return GetOverlappedResult(pipe_, &o, &done, FALSE);
}

bool PipeServer::WaitForViewer() {
    while (WaitForSingleObject(stop_, 0) == WAIT_TIMEOUT) {
        OVERLAPPED o{};
        o.hEvent = io_;
        ResetEvent(io_);
        DWORD unused = 0;
        if (ConnectNamedPipe(pipe_, &o) || GetLastError() == ERROR_PIPE_CONNECTED) return true;
        if (GetLastError() == ERROR_IO_PENDING) {
            if (Finish(o, unused, INFINITE)) return true;
        } else {
            Log(L"Waiting for a viewer failed: %lu", GetLastError());
            WaitForSingleObject(stop_, 500);
        }
        DisconnectNamedPipe(pipe_);
    }
    return false;
}

void PipeServer::Disconnect() { DisconnectNamedPipe(pipe_); }

bool PipeServer::Write(const void* from, DWORD bytes) {
    auto* at = static_cast<const uint8_t*>(from);
    while (bytes) {
        OVERLAPPED o{};
        o.hEvent = io_;
        ResetEvent(io_);
        if (!WriteFile(pipe_, at, bytes, nullptr, &o) && GetLastError() != ERROR_IO_PENDING) return false;
        DWORD done = 0;
        if (!Finish(o, done, 3000) || !done) return false;
        at += done;
        bytes -= done;
    }
    return true;
}

bool PipeServer::Send(const Frame& frame) {
    Header h;
    h.kind = Kind::Frame;
    h.width = frame.width;
    h.height = frame.height;
    h.payload = DWORD(frame.nv12.size());
    h.sequence = frame.sequence;
    return Valid(h) && Write(&h, sizeof h) && Write(frame.nv12.data(), h.payload);
}

bool PipeServer::Send(Status status) {
    Header h;
    h.status = status;
    return Write(&h, sizeof h);
}

}  // namespace molecam
