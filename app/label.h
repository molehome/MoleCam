#pragma once
#include <string>
namespace molecam {
// A small label at the top of the screen, for the person at the desk. It is left out of screen sharing and recordings.
// An empty text hides it. `strong` is for when others are not seeing a live picture. Call from the window's own thread.
void SetLabel(const std::wstring& text, bool strong);
}
