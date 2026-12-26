#include "registration.h"

#include <mfapi.h>
#include <mfidl.h>
#include <mfvirtualcamera.h>
#include <wrl/client.h>

#include "ids.h"

namespace molecam {
namespace {
// Windows recognises the camera by these exact arguments, so adding and removing must share them.
HRESULT Find(Microsoft::WRL::ComPtr<IMFVirtualCamera>& camera) {
    return MFCreateVirtualCamera(MFVirtualCameraType_SoftwareCameraSource, MFVirtualCameraLifetime_System,
                                 MFVirtualCameraAccess_CurrentUser, MOLECAM_CAMERA_NAME, MOLECAM_CLSID_WIDE, nullptr, 0, &camera);
}
}  // namespace

HRESULT AddCamera() {
    Microsoft::WRL::ComPtr<IMFVirtualCamera> camera;
    const HRESULT hr = Find(camera);
    return FAILED(hr) ? hr : camera->Start(nullptr);
}

HRESULT RemoveCamera() {
    Microsoft::WRL::ComPtr<IMFVirtualCamera> camera;
    const HRESULT hr = Find(camera);
    return FAILED(hr) ? hr : camera->Remove();
}

}  // namespace molecam
