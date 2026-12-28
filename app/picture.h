// The person's own picture, for others to see while they are gone.
//
// Choosing one happens in a second MoleCam process, which never sees the camera. Windows' file window can show places that are not on this
// computer, and a picture file could be made to do harm, so neither comes near the process that has the webcam. That one only ever reads
// the plain copy the second one leaves behind: a fixed number of bytes, with nothing in it to interpret.
#pragma once
#include <windows.h>

#include "image.h"

namespace molecam {

constexpr wchar_t kChoosePictureOption[] = L"--choose-picture";

// In the process that has the camera.
Frame LoadOwnPicture();        // empty if there is none
bool StartChoosingPicture();   // false if it is already open, or would not start
bool PictureChosen();          // asked now and then: true once, after a new picture has been chosen
void StopChoosingPicture();    // when MoleCam closes

// The whole of the second process.
int ChoosePicture();

}  // namespace molecam
