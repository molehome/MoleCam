// Asks MoleCamUpdate.exe about newer versions. Nothing here uses the network.
#pragma once
#include <windows.h>

#include <string>

namespace molecam {

class Updates {
public:
    // Starts the updater, unless it is busy. The window gets `message` when it is done, with what it said and what was asked.
    enum Ask : LPARAM { kQuietly, kCheck, kInstall };
    bool Start(HWND window, UINT message, Ask ask);
    void Done() { busy_ = false; }
    bool Busy() const { return busy_; }

    static bool Due();       // a day since the last look, or a few hours since one that failed
    static void Looked(bool answered);
    static std::wstring Found();  // a newer version, such as 1.2.3, or nothing

private:
    bool busy_ = false;
};

}  // namespace molecam
