#pragma once

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mftransform.h>
#include <mferror.h>
#include <deque>
#include <vector>

#include "LameMFTConfig.h"

extern "C" {
#include "lame.h"
}

extern const CLSID CLSID_LameMFTEncoder;

void LameMFTModuleObjectAddRef();
void LameMFTModuleObjectRelease();

class CLameMFTEncoder final : public IMFTransform
{
public:
    CLameMFTEncoder();
    ~CLameMFTEncoder();

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    STDMETHODIMP GetStreamLimits(DWORD*, DWORD*, DWORD*, DWORD*) override;
    STDMETHODIMP GetStreamCount(DWORD*, DWORD*) override;
    STDMETHODIMP GetStreamIDs(DWORD, DWORD*, DWORD, DWORD*) override;
    STDMETHODIMP GetInputStreamInfo(DWORD, MFT_INPUT_STREAM_INFO*) override;
    STDMETHODIMP GetOutputStreamInfo(DWORD, MFT_OUTPUT_STREAM_INFO*) override;
    STDMETHODIMP GetAttributes(IMFAttributes**) override;
    STDMETHODIMP GetInputStreamAttributes(DWORD, IMFAttributes**) override;
    STDMETHODIMP GetOutputStreamAttributes(DWORD, IMFAttributes**) override;
    STDMETHODIMP DeleteInputStream(DWORD) override;
    STDMETHODIMP AddInputStreams(DWORD, DWORD*) override;
    STDMETHODIMP GetInputAvailableType(DWORD, DWORD, IMFMediaType**) override;
    STDMETHODIMP GetOutputAvailableType(DWORD, DWORD, IMFMediaType**) override;
    STDMETHODIMP SetInputType(DWORD, IMFMediaType*, DWORD) override;
    STDMETHODIMP SetOutputType(DWORD, IMFMediaType*, DWORD) override;
    STDMETHODIMP GetInputCurrentType(DWORD, IMFMediaType**) override;
    STDMETHODIMP GetOutputCurrentType(DWORD, IMFMediaType**) override;
    STDMETHODIMP GetInputStatus(DWORD, DWORD*) override;
    STDMETHODIMP GetOutputStatus(DWORD*) override;
    STDMETHODIMP SetOutputBounds(LONGLONG, LONGLONG) override;
    STDMETHODIMP ProcessEvent(DWORD, IMFMediaEvent*) override;
    STDMETHODIMP ProcessMessage(MFT_MESSAGE_TYPE, ULONG_PTR) override;
    STDMETHODIMP ProcessInput(DWORD, IMFSample*, DWORD) override;
    STDMETHODIMP ProcessOutput(DWORD, DWORD, MFT_OUTPUT_DATA_BUFFER*, DWORD*) override;

private:
    struct Packet {
        std::vector<BYTE> bytes;
        LONGLONG time = 0;
        LONGLONG duration = 0;
        bool hasTime = false;
        bool hasDuration = false;
    };

    HRESULT ValidateInputType(IMFMediaType*, UINT32* rate = nullptr, UINT32* channels = nullptr) const;
    HRESULT ValidateOutputType(IMFMediaType*, UINT32* rate = nullptr, UINT32* channels = nullptr, UINT32* bitrate = nullptr) const;
    HRESULT CreateInputType(UINT32 rate, UINT32 channels, IMFMediaType**) const;
    HRESULT CreateOutputType(UINT32 rate, UINT32 channels, UINT32 bitrate, IMFMediaType**) const;
    HRESULT ConfigureEncoder();
    void CloseEncoder();
    void ClearPackets();
    HRESULT QueueEncoded(const BYTE*, DWORD, IMFSample* source);
    HRESULT QueueFlushBytes();
    UINT32 GetConfigUINT32(REFGUID key, UINT32 fallback) const;

    LONG refCount_;
    CRITICAL_SECTION lock_;
    IMFMediaType* inputType_;
    IMFMediaType* outputType_;
    IMFAttributes* attributes_;
    lame_t lame_;
    bool draining_;
    std::deque<Packet> packets_;
};
