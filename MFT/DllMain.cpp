#include "LameMFT.h"

#include <new>
#include <strsafe.h>

namespace {
HMODULE g_module = nullptr;
LONG g_locks = 0;
LONG g_objects = 0;

class ClassFactory final : public IClassFactory
{
public:
    ClassFactory() : refCount_(1) { InterlockedIncrement(&g_objects); }
    ~ClassFactory() { InterlockedDecrement(&g_objects); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
    {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IClassFactory) {
            *ppv = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&refCount_); }
    STDMETHODIMP_(ULONG) Release() override
    {
        ULONG value = (ULONG)InterlockedDecrement(&refCount_);
        if (!value) delete this;
        return value;
    }

    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) override
    {
        if (outer) return CLASS_E_NOAGGREGATION;
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        CLameMFTEncoder* encoder = new (std::nothrow) CLameMFTEncoder();
        if (!encoder) return E_OUTOFMEMORY;
        HRESULT hr = encoder->QueryInterface(riid, ppv);
        encoder->Release();
        return hr;
    }

    STDMETHODIMP LockServer(BOOL lock) override
    {
        if (lock) InterlockedIncrement(&g_locks);
        else InterlockedDecrement(&g_locks);
        return S_OK;
    }

private:
    LONG refCount_;
};

HRESULT RegisterComServer()
{
    wchar_t modulePath[MAX_PATH] = {};
    if (!GetModuleFileNameW(g_module, modulePath, _countof(modulePath)))
        return HRESULT_FROM_WIN32(GetLastError());

    wchar_t clsidText[64] = {};
    if (!StringFromGUID2(CLSID_LameMFTEncoder, clsidText, _countof(clsidText))) return E_FAIL;

    wchar_t keyPath[128] = {};
    HRESULT hr = StringCchPrintfW(keyPath, _countof(keyPath), L"CLSID\\%s", clsidText);
    if (FAILED(hr)) return hr;

    HKEY key = nullptr;
    LONG result = RegCreateKeyExW(HKEY_CLASSES_ROOT, keyPath, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr);
    if (result != ERROR_SUCCESS) return HRESULT_FROM_WIN32(result);

    const wchar_t friendly[] = L"LAME cVBRb MP3 Encoder MFT";
    result = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(friendly), sizeof(friendly));
    if (result == ERROR_SUCCESS) {
        HKEY inproc = nullptr;
        result = RegCreateKeyExW(key, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &inproc, nullptr);
        if (result == ERROR_SUCCESS) {
            result = RegSetValueExW(inproc, nullptr, 0, REG_SZ,
                reinterpret_cast<const BYTE*>(modulePath),
                (DWORD)((wcslen(modulePath) + 1) * sizeof(wchar_t)));
            if (result == ERROR_SUCCESS) {
                const wchar_t threading[] = L"Both";
                result = RegSetValueExW(inproc, L"ThreadingModel", 0, REG_SZ,
                    reinterpret_cast<const BYTE*>(threading), sizeof(threading));
            }
            RegCloseKey(inproc);
        }
    }
    RegCloseKey(key);
    return HRESULT_FROM_WIN32(result);
}

HRESULT UnregisterComServer()
{
    wchar_t clsidText[64] = {};
    if (!StringFromGUID2(CLSID_LameMFTEncoder, clsidText, _countof(clsidText))) return E_FAIL;
    wchar_t keyPath[128] = {};
    HRESULT hr = StringCchPrintfW(keyPath, _countof(keyPath), L"CLSID\\%s", clsidText);
    if (FAILED(hr)) return hr;
    LONG result = RegDeleteTreeW(HKEY_CLASSES_ROOT, keyPath);
    if (result == ERROR_FILE_NOT_FOUND) return S_OK;
    return HRESULT_FROM_WIN32(result);
}
}

void LameMFTModuleObjectAddRef()
{
    InterlockedIncrement(&g_objects);
}

void LameMFTModuleObjectRelease()
{
    InterlockedDecrement(&g_objects);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}

extern "C" STDAPI DllCanUnloadNow()
{
    return (g_locks == 0 && g_objects == 0) ? S_OK : S_FALSE;
}

extern "C" STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void** ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (clsid != CLSID_LameMFTEncoder) return CLASS_E_CLASSNOTAVAILABLE;
    ClassFactory* factory = new (std::nothrow) ClassFactory();
    if (!factory) return E_OUTOFMEMORY;
    HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}

extern "C" STDAPI DllRegisterServer()
{
    HRESULT hr = RegisterComServer();
    if (FAILED(hr)) return hr;

    MFT_REGISTER_TYPE_INFO input = { MFMediaType_Audio, MFAudioFormat_PCM };
    MFT_REGISTER_TYPE_INFO output = { MFMediaType_Audio, MFAudioFormat_MP3 };
    hr = MFTRegister(CLSID_LameMFTEncoder,
        MFT_CATEGORY_AUDIO_ENCODER,
        const_cast<LPWSTR>(L"LAME cVBRb MP3 Encoder"),
        MFT_ENUM_FLAG_SYNCMFT,
        1, &input, 1, &output, nullptr);
    if (FAILED(hr)) UnregisterComServer();
    return hr;
}

extern "C" STDAPI DllUnregisterServer()
{
    HRESULT mftHr = MFTUnregister(CLSID_LameMFTEncoder);
    HRESULT comHr = UnregisterComServer();
    return FAILED(mftHr) ? mftHr : comHr;
}
