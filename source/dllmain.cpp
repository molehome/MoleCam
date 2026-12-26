// How Windows finds and creates the camera.
#include "camera.h"

#include <string>

namespace molecam {

// Windows asks for this first. It is a bag of settings that can make the source.
class __declspec(uuid(MOLECAM_CLSID_TEXT)) Activator
    : public RuntimeClass<RuntimeClassFlags<ClassicCom>, ChainInterfaces<IMFActivate, IMFAttributes>> {
public:
    HRESULT RuntimeClassInitialize() { return MFCreateAttributes(&bag_, 4); }

    IFACEMETHODIMP ActivateObject(REFIID iid, void** object) override {
        if (!object) return E_POINTER;
        *object = nullptr;
        std::lock_guard hold(lock_);
        if (!source_) MOLECAM_TRY(Microsoft::WRL::MakeAndInitialize<Source>(&source_, bag_.Get()));
        return source_.CopyTo(iid, object);
    }
    IFACEMETHODIMP ShutdownObject() override { return S_OK; }
    IFACEMETHODIMP DetachObject() override {
        std::lock_guard hold(lock_);
        source_.Reset();
        return S_OK;
    }

    IFACEMETHODIMP GetItem(REFGUID k, PROPVARIANT* v) override { return bag_->GetItem(k, v); }
    IFACEMETHODIMP GetItemType(REFGUID k, MF_ATTRIBUTE_TYPE* t) override { return bag_->GetItemType(k, t); }
    IFACEMETHODIMP CompareItem(REFGUID k, REFPROPVARIANT v, BOOL* r) override { return bag_->CompareItem(k, v, r); }
    IFACEMETHODIMP Compare(IMFAttributes* o, MF_ATTRIBUTES_MATCH_TYPE t, BOOL* r) override { return bag_->Compare(o, t, r); }
    IFACEMETHODIMP GetUINT32(REFGUID k, UINT32* v) override { return bag_->GetUINT32(k, v); }
    IFACEMETHODIMP GetUINT64(REFGUID k, UINT64* v) override { return bag_->GetUINT64(k, v); }
    IFACEMETHODIMP GetDouble(REFGUID k, double* v) override { return bag_->GetDouble(k, v); }
    IFACEMETHODIMP GetGUID(REFGUID k, GUID* v) override { return bag_->GetGUID(k, v); }
    IFACEMETHODIMP GetStringLength(REFGUID k, UINT32* n) override { return bag_->GetStringLength(k, n); }
    IFACEMETHODIMP GetString(REFGUID k, LPWSTR v, UINT32 s, UINT32* n) override { return bag_->GetString(k, v, s, n); }
    IFACEMETHODIMP GetAllocatedString(REFGUID k, LPWSTR* v, UINT32* n) override { return bag_->GetAllocatedString(k, v, n); }
    IFACEMETHODIMP GetBlobSize(REFGUID k, UINT32* n) override { return bag_->GetBlobSize(k, n); }
    IFACEMETHODIMP GetBlob(REFGUID k, UINT8* v, UINT32 s, UINT32* n) override { return bag_->GetBlob(k, v, s, n); }
    IFACEMETHODIMP GetAllocatedBlob(REFGUID k, UINT8** v, UINT32* n) override { return bag_->GetAllocatedBlob(k, v, n); }
    IFACEMETHODIMP GetUnknown(REFGUID k, REFIID i, LPVOID* v) override { return bag_->GetUnknown(k, i, v); }
    IFACEMETHODIMP SetItem(REFGUID k, REFPROPVARIANT v) override { return bag_->SetItem(k, v); }
    IFACEMETHODIMP DeleteItem(REFGUID k) override { return bag_->DeleteItem(k); }
    IFACEMETHODIMP DeleteAllItems() override { return bag_->DeleteAllItems(); }
    IFACEMETHODIMP SetUINT32(REFGUID k, UINT32 v) override { return bag_->SetUINT32(k, v); }
    IFACEMETHODIMP SetUINT64(REFGUID k, UINT64 v) override { return bag_->SetUINT64(k, v); }
    IFACEMETHODIMP SetDouble(REFGUID k, double v) override { return bag_->SetDouble(k, v); }
    IFACEMETHODIMP SetGUID(REFGUID k, REFGUID v) override { return bag_->SetGUID(k, v); }
    IFACEMETHODIMP SetString(REFGUID k, LPCWSTR v) override { return bag_->SetString(k, v); }
    IFACEMETHODIMP SetBlob(REFGUID k, const UINT8* v, UINT32 n) override { return bag_->SetBlob(k, v, n); }
    IFACEMETHODIMP SetUnknown(REFGUID k, IUnknown* v) override { return bag_->SetUnknown(k, v); }
    IFACEMETHODIMP LockStore() override { return bag_->LockStore(); }
    IFACEMETHODIMP UnlockStore() override { return bag_->UnlockStore(); }
    IFACEMETHODIMP GetCount(UINT32* n) override { return bag_->GetCount(n); }
    IFACEMETHODIMP GetItemByIndex(UINT32 i, GUID* k, PROPVARIANT* v) override { return bag_->GetItemByIndex(i, k, v); }
    IFACEMETHODIMP CopyAllItems(IMFAttributes* to) override { return bag_->CopyAllItems(to); }

private:
    std::mutex lock_;
    ComPtr<IMFAttributes> bag_;
    ComPtr<Source> source_;
};

class Factory : public Microsoft::WRL::ClassFactory<> {
public:
    IFACEMETHODIMP CreateInstance(IUnknown* outer, REFIID iid, void** object) override {
        if (!object) return E_POINTER;
        *object = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        ComPtr<Activator> activator;
        MOLECAM_TRY(Microsoft::WRL::MakeAndInitialize<Activator>(&activator));
        return activator.CopyTo(iid, object);
    }
};

}  // namespace molecam

static HMODULE g_module;
static constexpr wchar_t kClassKey[] = L"Software\\Classes\\CLSID\\" MOLECAM_CLSID_WIDE;

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
    }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID clsid, REFIID iid, LPVOID* object) {
    if (!object) return E_POINTER;
    *object = nullptr;
    if (clsid != __uuidof(molecam::Activator)) return CLASS_E_CLASSNOTAVAILABLE;
    const auto factory = Microsoft::WRL::Make<molecam::Factory>();
    return factory ? factory.CopyTo(iid, object) : E_OUTOFMEMORY;
}

STDAPI DllCanUnloadNow() {
    return Microsoft::WRL::Module<Microsoft::WRL::InProc>::GetModule().GetObjectCount() ? S_FALSE : S_OK;
}

// It has to be registered for the whole computer: the Windows camera service does not see per-user entries.
STDAPI DllRegisterServer() {
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(g_module, path, MAX_PATH);
    if (!length || length == MAX_PATH) return E_FAIL;
    HKEY key;
    LSTATUS e = RegCreateKeyExW(HKEY_LOCAL_MACHINE, (std::wstring(kClassKey) + L"\\InprocServer32").c_str(), 0, nullptr, 0,
                                KEY_WRITE, nullptr, &key, nullptr);
    if (e) return HRESULT_FROM_WIN32(e);
    e = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(path), (length + 1) * sizeof(wchar_t));
    if (!e) e = RegSetValueExW(key, L"ThreadingModel", 0, REG_SZ, reinterpret_cast<const BYTE*>(L"Both"), sizeof L"Both");
    RegCloseKey(key);
    return HRESULT_FROM_WIN32(e);
}

STDAPI DllUnregisterServer() {
    const LSTATUS e = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kClassKey);
    return e == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(e);
}
