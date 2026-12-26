// The sending end of the link to the camera DLL. One viewer at a time, which is all Windows ever opens:
// its camera service shares a single source between every app that is watching.
#pragma once
#include <windows.h>

#include "image.h"

namespace molecam {

class PipeServer {
public:
    explicit PipeServer(HANDLE stop) : stop_(stop) {}
    ~PipeServer();
    HRESULT Open(bool for_tests = false);  // for_tests: this person's programs may connect, as the camera is then one of them
    bool WaitForViewer();  // false when stopping
    bool Send(const Frame& frame);
    bool Send(Status status);
    void Disconnect();

private:
    bool Write(const void* from, DWORD bytes);
    bool Finish(OVERLAPPED& o, DWORD& done, DWORD timeout);

    HANDLE stop_;
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    HANDLE io_ = nullptr;
};

}  // namespace molecam
