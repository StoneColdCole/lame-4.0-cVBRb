#include "LameMFT.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <new>

const CLSID CLSID_LameMFTEncoder =
{ 0x2e9d3c76, 0x55f8, 0x4d90, { 0x9d, 0x1b, 0xb6, 0xd8, 0x5c, 0x32, 0xa9, 0xe1 } };

namespace {
constexpr DWORD kStreamId = 0;
constexpr UINT32 kDefaultBitrate = 192000;
constexpr UINT32 kDefaultVbrQuality = 0;
constexpr UINT32 kDefaultVbrMinBitrate = 192000;
constexpr UINT32 kDefaultVbrHardMin = 1;
constexpr UINT32 kDefaultBitrateBoost = 2;

constexpr UINT32 kRates[] = { 32000, 44100, 48000 };
constexpr UINT32 kChannels[] = { 1, 2 };
constexpr UINT32 kBitrates[] = {
    32000, 40000, 48000, 56000, 64000, 80000, 96000,
    112000, 128000, 160000, 192000, 224000, 256000, 320000
};

class AutoLock {
public:
    explicit AutoLock(CRITICAL_SECTION* cs) : cs_(cs) { EnterCriticalSection(cs_); }
    ~AutoLock() { LeaveCriticalSection(cs_); }
private:
    CRITICAL_SECTION* cs_;
};

template <typename T> void SafeRelease(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

bool IsSupportedBitrate(UINT32 bitrate)
{
    return std::find(std::begin(kBitrates), std::end(kBitrates), bitrate) != std::end(kBitrates);
}
}

CLameMFTEncoder::CLameMFTEncoder()
    : refCount_(1), inputType_(nullptr), outputType_(nullptr), attributes_(nullptr),
      lame_(nullptr), draining_(false)
{
    InitializeCriticalSection(&lock_);
    LameMFTModuleObjectAddRef();

    if (SUCCEEDED(MFCreateAttributes(&attributes_, 8))) {
        attributes_->SetUINT32(LAME_MFT_ATTR_MODE, LAME_MFT_MODE_CBR);
        attributes_->SetUINT32(LAME_MFT_ATTR_BITRATE, kDefaultBitrate);
        attributes_->SetUINT32(LAME_MFT_ATTR_VBR_QUALITY, kDefaultVbrQuality);
        attributes_->SetUINT32(LAME_MFT_ATTR_VBR_MIN_BITRATE, kDefaultVbrMinBitrate);
        attributes_->SetUINT32(LAME_MFT_ATTR_VBR_HARD_MIN, kDefaultVbrHardMin);
        attributes_->SetUINT32(LAME_MFT_ATTR_BITRATE_BOOST, kDefaultBitrateBoost);
    }
}

CLameMFTEncoder::~CLameMFTEncoder()
{
    CloseEncoder();
    SafeRelease(inputType_);
    SafeRelease(outputType_);
    SafeRelease(attributes_);
    ClearPackets();
    DeleteCriticalSection(&lock_);
    LameMFTModuleObjectRelease();
}

STDMETHODIMP CLameMFTEncoder::QueryInterface(REFIID riid, void** ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == __uuidof(IMFTransform)) {
        *ppv = static_cast<IMFTransform*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) CLameMFTEncoder::AddRef() { return (ULONG)InterlockedIncrement(&refCount_); }
STDMETHODIMP_(ULONG) CLameMFTEncoder::Release()
{
    ULONG value = (ULONG)InterlockedDecrement(&refCount_);
    if (!value) delete this;
    return value;
}

STDMETHODIMP CLameMFTEncoder::GetStreamLimits(DWORD* inMin, DWORD* inMax, DWORD* outMin, DWORD* outMax)
{
    if (!inMin || !inMax || !outMin || !outMax) return E_POINTER;
    *inMin = *inMax = *outMin = *outMax = 1;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetStreamCount(DWORD* inputs, DWORD* outputs)
{
    if (!inputs || !outputs) return E_POINTER;
    *inputs = 1; *outputs = 1;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetStreamIDs(DWORD, DWORD*, DWORD, DWORD*) { return E_NOTIMPL; }

STDMETHODIMP CLameMFTEncoder::GetInputStreamInfo(DWORD id, MFT_INPUT_STREAM_INFO* info)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!info) return E_POINTER;
    ZeroMemory(info, sizeof(*info));
    info->dwFlags = MFT_INPUT_STREAM_WHOLE_SAMPLES |
                    MFT_INPUT_STREAM_SINGLE_SAMPLE_PER_BUFFER |
                    MFT_INPUT_STREAM_FIXED_SAMPLE_SIZE |
                    MFT_INPUT_STREAM_DOES_NOT_ADDREF;
    info->cbSize = 2;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetOutputStreamInfo(DWORD id, MFT_OUTPUT_STREAM_INFO* info)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!info) return E_POINTER;
    ZeroMemory(info, sizeof(*info));
    info->dwFlags = MFT_OUTPUT_STREAM_WHOLE_SAMPLES |
                    MFT_OUTPUT_STREAM_SINGLE_SAMPLE_PER_BUFFER |
                    MFT_OUTPUT_STREAM_PROVIDES_SAMPLES;
    info->cbSize = 8192;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetAttributes(IMFAttributes** attributes)
{
    if (!attributes) return E_POINTER;
    *attributes = nullptr;
    AutoLock lock(&lock_);
    if (!attributes_) return E_OUTOFMEMORY;
    attributes_->AddRef();
    *attributes = attributes_;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetInputStreamAttributes(DWORD id, IMFAttributes** attributes)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!attributes) return E_POINTER;
    *attributes = nullptr;
    return E_NOTIMPL;
}

STDMETHODIMP CLameMFTEncoder::GetOutputStreamAttributes(DWORD id, IMFAttributes** attributes)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!attributes) return E_POINTER;
    *attributes = nullptr;
    return E_NOTIMPL;
}

STDMETHODIMP CLameMFTEncoder::DeleteInputStream(DWORD) { return E_NOTIMPL; }
STDMETHODIMP CLameMFTEncoder::AddInputStreams(DWORD, DWORD*) { return E_NOTIMPL; }

HRESULT CLameMFTEncoder::CreateInputType(UINT32 rate, UINT32 channels, IMFMediaType** type) const
{
    if (!type) return E_POINTER;
    *type = nullptr;
    IMFMediaType* mt = nullptr;
    HRESULT hr = MFCreateMediaType(&mt);
    if (FAILED(hr)) return hr;
    if (SUCCEEDED(hr)) hr = mt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    if (SUCCEEDED(hr)) hr = mt->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, channels * 2);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * channels * 2);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
    if (SUCCEEDED(hr)) *type = mt; else mt->Release();
    return hr;
}

HRESULT CLameMFTEncoder::CreateOutputType(UINT32 rate, UINT32 channels, UINT32 bitrate, IMFMediaType** type) const
{
    if (!type) return E_POINTER;
    *type = nullptr;
    if (!IsSupportedBitrate(bitrate)) return MF_E_INVALIDMEDIATYPE;

    IMFMediaType* mt = nullptr;
    HRESULT hr = MFCreateMediaType(&mt);
    if (FAILED(hr)) return hr;
    if (SUCCEEDED(hr)) hr = mt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    if (SUCCEEDED(hr)) hr = mt->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_MP3);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bitrate / 8);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 1);
    if (SUCCEEDED(hr)) hr = mt->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 0);
    if (SUCCEEDED(hr)) *type = mt; else mt->Release();
    return hr;
}

HRESULT CLameMFTEncoder::ValidateInputType(IMFMediaType* type, UINT32* rate, UINT32* channels) const
{
    if (!type) return E_POINTER;
    GUID major = GUID_NULL, subtype = GUID_NULL;
    UINT32 r = 0, c = 0, bits = 0;
    if (FAILED(type->GetGUID(MF_MT_MAJOR_TYPE, &major)) || major != MFMediaType_Audio) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetGUID(MF_MT_SUBTYPE, &subtype)) || subtype != MFAudioFormat_PCM) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &r))) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &c))) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits)) || bits != 16) return MF_E_INVALIDMEDIATYPE;
    if (std::find(std::begin(kRates), std::end(kRates), r) == std::end(kRates) || (c != 1 && c != 2)) return MF_E_INVALIDMEDIATYPE;
    if (rate) *rate = r;
    if (channels) *channels = c;
    return S_OK;
}

HRESULT CLameMFTEncoder::ValidateOutputType(IMFMediaType* type, UINT32* rate, UINT32* channels, UINT32* bitrate) const
{
    if (!type) return E_POINTER;
    GUID major = GUID_NULL, subtype = GUID_NULL;
    UINT32 r = 0, c = 0, avg = 0;
    if (FAILED(type->GetGUID(MF_MT_MAJOR_TYPE, &major)) || major != MFMediaType_Audio) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetGUID(MF_MT_SUBTYPE, &subtype)) || subtype != MFAudioFormat_MP3) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &r))) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &c))) return MF_E_INVALIDMEDIATYPE;
    if (FAILED(type->GetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, &avg))) return MF_E_INVALIDMEDIATYPE;
    const UINT32 bps = avg * 8;
    if (!IsSupportedBitrate(bps)) return MF_E_INVALIDMEDIATYPE;
    if (std::find(std::begin(kRates), std::end(kRates), r) == std::end(kRates) || (c != 1 && c != 2)) return MF_E_INVALIDMEDIATYPE;
    if (rate) *rate = r;
    if (channels) *channels = c;
    if (bitrate) *bitrate = bps;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetInputAvailableType(DWORD id, DWORD index, IMFMediaType** type)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!type) return E_POINTER;
    constexpr DWORD total = (DWORD)(_countof(kRates) * _countof(kChannels));
    if (index >= total) return MF_E_NO_MORE_TYPES;
    return CreateInputType(kRates[index / _countof(kChannels)], kChannels[index % _countof(kChannels)], type);
}

STDMETHODIMP CLameMFTEncoder::GetOutputAvailableType(DWORD id, DWORD index, IMFMediaType** type)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!type) return E_POINTER;
    AutoLock lock(&lock_);

    if (inputType_) {
        constexpr DWORD total = (DWORD)_countof(kBitrates);
        if (index >= total) return MF_E_NO_MORE_TYPES;
        UINT32 rate = 0, channels = 0;
        HRESULT hr = ValidateInputType(inputType_, &rate, &channels);
        if (FAILED(hr)) return hr;
        return CreateOutputType(rate, channels, kBitrates[index], type);
    }

    constexpr DWORD perRateChannel = (DWORD)_countof(kBitrates);
    constexpr DWORD rateChannelCount = (DWORD)(_countof(kRates) * _countof(kChannels));
    constexpr DWORD total = rateChannelCount * perRateChannel;
    if (index >= total) return MF_E_NO_MORE_TYPES;

    const DWORD rc = index / perRateChannel;
    const DWORD b = index % perRateChannel;
    return CreateOutputType(
        kRates[rc / _countof(kChannels)],
        kChannels[rc % _countof(kChannels)],
        kBitrates[b],
        type);
}

STDMETHODIMP CLameMFTEncoder::SetInputType(DWORD id, IMFMediaType* type, DWORD flags)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    AutoLock lock(&lock_);
    if (!type) {
        if (flags & MFT_SET_TYPE_TEST_ONLY) return S_OK;
        SafeRelease(inputType_); CloseEncoder(); ClearPackets(); return S_OK;
    }
    UINT32 rate = 0, channels = 0;
    HRESULT hr = ValidateInputType(type, &rate, &channels);
    if (FAILED(hr)) return hr;
    if (outputType_) {
        UINT32 orate = 0, ochannels = 0;
        hr = ValidateOutputType(outputType_, &orate, &ochannels, nullptr);
        if (FAILED(hr) || orate != rate || ochannels != channels) return MF_E_INVALIDMEDIATYPE;
    }
    if (flags & MFT_SET_TYPE_TEST_ONLY) return S_OK;
    type->AddRef(); SafeRelease(inputType_); inputType_ = type;
    return ConfigureEncoder();
}

STDMETHODIMP CLameMFTEncoder::SetOutputType(DWORD id, IMFMediaType* type, DWORD flags)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    AutoLock lock(&lock_);
    if (!type) {
        if (flags & MFT_SET_TYPE_TEST_ONLY) return S_OK;
        SafeRelease(outputType_); CloseEncoder(); ClearPackets(); return S_OK;
    }
    UINT32 rate = 0, channels = 0, bitrate = 0;
    HRESULT hr = ValidateOutputType(type, &rate, &channels, &bitrate);
    if (FAILED(hr)) return hr;
    if (inputType_) {
        UINT32 irate = 0, ichannels = 0;
        hr = ValidateInputType(inputType_, &irate, &ichannels);
        if (FAILED(hr) || irate != rate || ichannels != channels) return MF_E_INVALIDMEDIATYPE;
    }
    if (flags & MFT_SET_TYPE_TEST_ONLY) return S_OK;

    if (attributes_) attributes_->SetUINT32(LAME_MFT_ATTR_BITRATE, bitrate);

    type->AddRef(); SafeRelease(outputType_); outputType_ = type;
    return ConfigureEncoder();
}

STDMETHODIMP CLameMFTEncoder::GetInputCurrentType(DWORD id, IMFMediaType** type)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!type) return E_POINTER;
    AutoLock lock(&lock_);
    if (!inputType_) return MF_E_TRANSFORM_TYPE_NOT_SET;
    *type = inputType_; (*type)->AddRef(); return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetOutputCurrentType(DWORD id, IMFMediaType** type)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!type) return E_POINTER;
    AutoLock lock(&lock_);
    if (!outputType_) return MF_E_TRANSFORM_TYPE_NOT_SET;
    *type = outputType_; (*type)->AddRef(); return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetInputStatus(DWORD id, DWORD* flags)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!flags) return E_POINTER;
    AutoLock lock(&lock_);
    *flags = (!draining_ && packets_.empty() && inputType_ && outputType_) ? MFT_INPUT_STATUS_ACCEPT_DATA : 0;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::GetOutputStatus(DWORD* flags)
{
    if (!flags) return E_POINTER;
    AutoLock lock(&lock_);
    *flags = packets_.empty() ? 0 : MFT_OUTPUT_STATUS_SAMPLE_READY;
    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::SetOutputBounds(LONGLONG, LONGLONG) { return E_NOTIMPL; }
STDMETHODIMP CLameMFTEncoder::ProcessEvent(DWORD id, IMFMediaEvent*) { return id == kStreamId ? E_NOTIMPL : MF_E_INVALIDSTREAMNUMBER; }

UINT32 CLameMFTEncoder::GetConfigUINT32(REFGUID key, UINT32 fallback) const
{
    if (!attributes_) return fallback;
    UINT32 value = fallback;
    if (FAILED(attributes_->GetUINT32(key, &value))) return fallback;
    return value;
}

HRESULT CLameMFTEncoder::ConfigureEncoder()
{
    CloseEncoder();
    ClearPackets();
    draining_ = false;

    if (attributes_)
        attributes_->DeleteItem(LAME_MFT_ATTR_LAMETAG_FRAME);
    if (!inputType_ || !outputType_) return S_OK;

    UINT32 rate = 0, channels = 0, mediaBitrate = 0, orate = 0, ochannels = 0;
    HRESULT hr = ValidateInputType(inputType_, &rate, &channels);
    if (FAILED(hr)) return hr;
    hr = ValidateOutputType(outputType_, &orate, &ochannels, &mediaBitrate);
    if (FAILED(hr) || orate != rate || ochannels != channels) return MF_E_INVALIDMEDIATYPE;

    const UINT32 mode = GetConfigUINT32(LAME_MFT_ATTR_MODE, LAME_MFT_MODE_CBR);
    const UINT32 bitrate = GetConfigUINT32(LAME_MFT_ATTR_BITRATE, mediaBitrate);
    const UINT32 quality = GetConfigUINT32(LAME_MFT_ATTR_VBR_QUALITY, kDefaultVbrQuality);
    const UINT32 minBitrate = GetConfigUINT32(LAME_MFT_ATTR_VBR_MIN_BITRATE, kDefaultVbrMinBitrate);
    const UINT32 hardMin = GetConfigUINT32(LAME_MFT_ATTR_VBR_HARD_MIN, kDefaultVbrHardMin);
    const UINT32 boost = GetConfigUINT32(LAME_MFT_ATTR_BITRATE_BOOST, kDefaultBitrateBoost);

    if (mode > LAME_MFT_MODE_CVBRB) return E_INVALIDARG;
    if (!IsSupportedBitrate(bitrate)) return E_INVALIDARG;
    if (quality > 9) return E_INVALIDARG;
    if (minBitrate != 0 && !IsSupportedBitrate(minBitrate)) return E_INVALIDARG;
    if (hardMin > 1) return E_INVALIDARG;
    if (boost > 3) return E_INVALIDARG;

    lame_ = lame_init();
    if (!lame_) return E_OUTOFMEMORY;

    if (lame_set_in_samplerate(lame_, (int)rate) < 0 ||
        lame_set_out_samplerate(lame_, (int)rate) < 0 ||
        lame_set_num_channels(lame_, (int)channels) < 0) {
        CloseEncoder();
        return E_FAIL;
    }

    if (channels == 1 && lame_set_mode(lame_, MONO) < 0) {
        CloseEncoder();
        return E_FAIL;
    }

    if (mode == LAME_MFT_MODE_CBR) {
        if (lame_set_brate(lame_, (int)(bitrate / 1000)) < 0 ||
            lame_set_VBR(lame_, vbr_off) < 0) {
            CloseEncoder();
            return E_FAIL;
        }
    } else {
        if (lame_set_VBR(lame_, vbr_mtrh) < 0 ||
            lame_set_VBR_q(lame_, (int)quality) < 0) {
            CloseEncoder();
            return E_FAIL;
        }

        if (minBitrate != 0 && lame_set_VBR_min_bitrate_kbps(lame_, (int)(minBitrate / 1000)) < 0) {
            CloseEncoder();
            return E_FAIL;
        }

        if (mode == LAME_MFT_MODE_CVBRB) {
            if (lame_set_VBR_hard_min(lame_, hardMin ? 1 : 0) < 0 ||
                lame_set_bitrate_boost(lame_, (int)boost) < 0) {
                CloseEncoder();
                return E_FAIL;
            }
        } else {
            // Normal VBR deliberately disables the fork-specific upward bias.
            if (lame_set_VBR_hard_min(lame_, 0) < 0 ||
                lame_set_bitrate_boost(lame_, 0) < 0) {
                CloseEncoder();
                return E_FAIL;
            }
        }
    }

    if (lame_init_params(lame_) < 0) {
        CloseEncoder();
        return E_FAIL;
    }
    return S_OK;
}

void CLameMFTEncoder::CloseEncoder()
{
    if (lame_) { lame_close(lame_); lame_ = nullptr; }
}

void CLameMFTEncoder::ClearPackets() { packets_.clear(); }

HRESULT CLameMFTEncoder::QueueEncoded(const BYTE* data, DWORD size, IMFSample* source)
{
    if (!data || !size) return S_OK;
    Packet p;
    p.bytes.assign(data, data + size);
    if (source) {
        LONGLONG v = 0;
        if (SUCCEEDED(source->GetSampleTime(&v))) { p.time = v; p.hasTime = true; }
        if (SUCCEEDED(source->GetSampleDuration(&v))) { p.duration = v; p.hasDuration = true; }
    }
    packets_.push_back(std::move(p));
    return S_OK;
}

HRESULT CLameMFTEncoder::QueueFlushBytes()
{
    if (!lame_)
        return S_OK;

    std::vector<BYTE> out(7200);

    int written = lame_encode_flush(
        lame_,
        out.data(),
        (int)out.size());

    if (written < 0)
        return E_FAIL;

    HRESULT hr = QueueEncoded(
        out.data(),
        (DWORD)written,
        nullptr);

    if (FAILED(hr))
        return hr;

    // LAME can only produce the final Xing/LAME tag after encoding and flush
    // have completed. The MFT cannot seek in a downstream file, so expose the
    // completed frame to the host as an IMFAttributes blob.
    if (attributes_) {
        const size_t required =
            lame_get_lametag_frame(
                lame_,
                nullptr,
                0);

        if (required > 0 &&
            required <= 64 * 1024) {

            std::vector<BYTE> tag(required);

            const size_t actual =
                lame_get_lametag_frame(
                    lame_,
                    tag.data(),
                    tag.size());

            if (actual > 0 &&
                actual <= tag.size()) {

                hr = attributes_->SetBlob(
                    LAME_MFT_ATTR_LAMETAG_FRAME,
                    tag.data(),
                    (UINT32)actual);

                if (FAILED(hr))
                    return hr;
            }
        }
    }

    return S_OK;
}

STDMETHODIMP CLameMFTEncoder::ProcessMessage(MFT_MESSAGE_TYPE message, ULONG_PTR)
{
    AutoLock lock(&lock_);
    switch (message) {
    case MFT_MESSAGE_COMMAND_FLUSH:
        return ConfigureEncoder();
    case MFT_MESSAGE_NOTIFY_BEGIN_STREAMING:
        return ConfigureEncoder();
    case MFT_MESSAGE_NOTIFY_START_OF_STREAM:
        draining_ = false; return S_OK;
    case MFT_MESSAGE_COMMAND_DRAIN:
        if (!inputType_ || !outputType_) return MF_E_TRANSFORM_TYPE_NOT_SET;
        draining_ = true; return QueueFlushBytes();
    case MFT_MESSAGE_NOTIFY_END_OF_STREAM:
        return S_OK;
    case MFT_MESSAGE_NOTIFY_END_STREAMING:
        CloseEncoder(); ClearPackets(); draining_ = false; return S_OK;
    default:
        return S_OK;
    }
}

STDMETHODIMP CLameMFTEncoder::ProcessInput(DWORD id, IMFSample* sample, DWORD flags)
{
    if (id != kStreamId) return MF_E_INVALIDSTREAMNUMBER;
    if (!sample) return E_POINTER;
    if (flags != 0) return E_INVALIDARG;
    AutoLock lock(&lock_);
    if (!inputType_ || !outputType_ || !lame_) return MF_E_TRANSFORM_TYPE_NOT_SET;
    if (draining_ || !packets_.empty()) return MF_E_NOTACCEPTING;

    IMFMediaBuffer* buffer = nullptr;
    HRESULT hr = sample->ConvertToContiguousBuffer(&buffer);
    if (FAILED(hr)) return hr;
    BYTE* data = nullptr;
    DWORD maxLen = 0, curLen = 0;
    hr = buffer->Lock(&data, &maxLen, &curLen);
    if (FAILED(hr)) { buffer->Release(); return hr; }

    UINT32 rate = 0, channels = 0;
    hr = ValidateInputType(inputType_, &rate, &channels);
    const DWORD frameBytes = channels * sizeof(short);
    if (SUCCEEDED(hr) && (!frameBytes || curLen % frameBytes != 0)) hr = MF_E_INVALIDMEDIATYPE;

    int written = 0;
    std::vector<BYTE> encoded;
    if (SUCCEEDED(hr)) {
        const int frames = (int)(curLen / frameBytes);
        const int capacity = (std::max)((int)(1.25 * frames + 7200), 7200);
        encoded.resize((size_t)capacity);
        const short* pcm = reinterpret_cast<const short*>(data);
        if (channels == 2) {
            written = lame_encode_buffer_interleaved(lame_, const_cast<short*>(pcm), frames, encoded.data(), capacity);
        } else {
            written = lame_encode_buffer(lame_, pcm, pcm, frames, encoded.data(), capacity);
        }
        if (written < 0) hr = E_FAIL;
    }

    buffer->Unlock();
    buffer->Release();
    if (FAILED(hr)) return hr;
    return QueueEncoded(encoded.data(), (DWORD)written, sample);
}

STDMETHODIMP CLameMFTEncoder::ProcessOutput(DWORD flags, DWORD count, MFT_OUTPUT_DATA_BUFFER* outputs, DWORD* status)
{
    if (flags != 0) return E_INVALIDARG;
    if (!outputs || !status) return E_POINTER;
    if (count < 1) return E_INVALIDARG;
    AutoLock lock(&lock_);
    *status = 0;
    if (!inputType_ || !outputType_) return MF_E_TRANSFORM_TYPE_NOT_SET;
    if (packets_.empty()) {
        if (draining_) draining_ = false;
        return MF_E_TRANSFORM_NEED_MORE_INPUT;
    }

    Packet packet = std::move(packets_.front());
    packets_.pop_front();
    IMFSample* sample = nullptr;
    IMFMediaBuffer* buffer = nullptr;
    HRESULT hr = MFCreateSample(&sample);
    if (SUCCEEDED(hr)) hr = MFCreateMemoryBuffer((DWORD)packet.bytes.size(), &buffer);
    BYTE* dst = nullptr;
    DWORD maxLen = 0;
    if (SUCCEEDED(hr)) hr = buffer->Lock(&dst, &maxLen, nullptr);
    if (SUCCEEDED(hr)) {
        memcpy(dst, packet.bytes.data(), packet.bytes.size());
        buffer->Unlock();
        hr = buffer->SetCurrentLength((DWORD)packet.bytes.size());
    }
    if (SUCCEEDED(hr)) hr = sample->AddBuffer(buffer);
    if (SUCCEEDED(hr) && packet.hasTime) hr = sample->SetSampleTime(packet.time);
    if (SUCCEEDED(hr) && packet.hasDuration) hr = sample->SetSampleDuration(packet.duration);
    if (SUCCEEDED(hr)) {
        outputs[0].dwStreamID = kStreamId;
        outputs[0].dwStatus = 0;
        outputs[0].pEvents = nullptr;
        outputs[0].pSample = sample;
        sample = nullptr;
    }
    SafeRelease(buffer);
    SafeRelease(sample);
    return hr;
}
