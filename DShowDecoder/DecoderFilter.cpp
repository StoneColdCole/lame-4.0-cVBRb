#include <windows.h>
#include <mmreg.h>
#include <uuids.h>
#include <algorithm>
#include <new>

#include "DecoderFilter.h"

// {A6D67D38-9030-4ED5-9E82-C0D46C9D6242}
const CLSID CLSID_LameMP3Decoder =
{ 0xa6d67d38, 0x9030, 0x4ed5, { 0x9e, 0x82, 0xc0, 0xd4, 0x6c, 0x9d, 0x62, 0x42 } };

namespace
{
constexpr LONG kDefaultRate = 44100;
constexpr WORD kDefaultChannels = 2;
constexpr LONG kOutputBufferBytes = 1024 * 1024;
constexpr REFERENCE_TIME kUnitsPerSecond = 10000000LL;

bool IsMp3Subtype(const GUID& subtype)
{
    return subtype == MEDIASUBTYPE_MPEG1AudioPayload ||
           subtype == MEDIASUBTYPE_MPEG1Audio ||
           subtype == MEDIASUBTYPE_MPEG1AudioPayload ||
           subtype == MEDIASUBTYPE_MPEG2_AUDIO;
}
}

CUnknown* WINAPI CLameMP3Decoder::CreateInstance(LPUNKNOWN punk, HRESULT* phr)
{
    auto* filter = new (std::nothrow) CLameMP3Decoder(punk, phr);
    if (!filter && phr)
        *phr = E_OUTOFMEMORY;
    return filter;
}

CLameMP3Decoder::CLameMP3Decoder(LPUNKNOWN punk, HRESULT* phr)
    : CTransformFilter(NAME("LAME MP3 Decoder"), punk, CLSID_LameMP3Decoder),
      decoder_(nullptr),
      sample_rate_(kDefaultRate),
      channels_(kDefaultChannels),
      next_time_(0),
      have_next_time_(false)
{
    if (phr)
        *phr = S_OK;
}

CLameMP3Decoder::~CLameMP3Decoder()
{
    if (decoder_)
        hip_decode_exit(decoder_);
}

HRESULT CLameMP3Decoder::ResetDecoder()
{
    if (decoder_) {
        hip_decode_exit(decoder_);
        decoder_ = nullptr;
    }

    decoder_ = hip_decode_init();
    have_next_time_ = false;
    next_time_ = 0;
    return decoder_ ? S_OK : E_OUTOFMEMORY;
}

HRESULT CLameMP3Decoder::ReadInputFormat(const CMediaType& mt, LONG& rate, WORD& channels) const
{
    if (mt.formattype != FORMAT_WaveFormatEx || mt.cbFormat < sizeof(WAVEFORMATEX) || !mt.pbFormat)
        return VFW_E_TYPE_NOT_ACCEPTED;

    const auto* wf = reinterpret_cast<const WAVEFORMATEX*>(mt.pbFormat);
    rate = wf->nSamplesPerSec ? static_cast<LONG>(wf->nSamplesPerSec) : kDefaultRate;
    channels = (wf->nChannels == 1 || wf->nChannels == 2) ? wf->nChannels : kDefaultChannels;
    return S_OK;
}

HRESULT CLameMP3Decoder::CheckInputType(const CMediaType* mtIn)
{
    if (!mtIn || mtIn->majortype != MEDIATYPE_Audio || !IsMp3Subtype(mtIn->subtype))
        return VFW_E_TYPE_NOT_ACCEPTED;

    LONG rate = 0;
    WORD channels = 0;
    return ReadInputFormat(*mtIn, rate, channels);
}

HRESULT CLameMP3Decoder::ConfigurePcmType(CMediaType* mtOut, LONG rate, WORD channels) const
{
    if (!mtOut || rate <= 0 || (channels != 1 && channels != 2))
        return E_INVALIDARG;

    WAVEFORMATEX wf{};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = channels;
    wf.nSamplesPerSec = static_cast<DWORD>(rate);
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = static_cast<WORD>(channels * sizeof(short));
    wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign;
    wf.cbSize = 0;

    mtOut->InitMediaType();
    mtOut->SetType(&MEDIATYPE_Audio);
    mtOut->SetSubtype(&MEDIASUBTYPE_PCM);
    mtOut->SetFormatType(&FORMAT_WaveFormatEx);
    mtOut->SetTemporalCompression(FALSE);
    mtOut->SetSampleSize(wf.nBlockAlign);
    return mtOut->SetFormat(reinterpret_cast<BYTE*>(&wf), sizeof(wf)) ? S_OK : E_OUTOFMEMORY;
}

HRESULT CLameMP3Decoder::CheckTransform(const CMediaType* mtIn, const CMediaType* mtOut)
{
    if (FAILED(CheckInputType(mtIn)) || !mtOut)
        return VFW_E_TYPE_NOT_ACCEPTED;

    if (mtOut->majortype != MEDIATYPE_Audio || mtOut->subtype != MEDIASUBTYPE_PCM ||
        mtOut->formattype != FORMAT_WaveFormatEx || mtOut->cbFormat < sizeof(WAVEFORMATEX))
        return VFW_E_TYPE_NOT_ACCEPTED;

    const auto* wf = reinterpret_cast<const WAVEFORMATEX*>(mtOut->pbFormat);
    return (wf && wf->wFormatTag == WAVE_FORMAT_PCM && wf->wBitsPerSample == 16 &&
            (wf->nChannels == 1 || wf->nChannels == 2)) ? S_OK : VFW_E_TYPE_NOT_ACCEPTED;
}

HRESULT CLameMP3Decoder::GetMediaType(int position, CMediaType* mtOut)
{
    if (position < 0)
        return E_INVALIDARG;
    if (position > 0)
        return VFW_S_NO_MORE_ITEMS;
    if (!m_pInput || !m_pInput->IsConnected())
        return E_UNEXPECTED;

    LONG rate = kDefaultRate;
    WORD channels = kDefaultChannels;
    const HRESULT hr = ReadInputFormat(m_pInput->CurrentMediaType(), rate, channels);
    if (FAILED(hr))
        return hr;

    sample_rate_ = rate;
    channels_ = channels;
    return ConfigurePcmType(mtOut, rate, channels);
}

HRESULT CLameMP3Decoder::DecideBufferSize(IMemAllocator* allocator, ALLOCATOR_PROPERTIES* properties)
{
    if (!allocator || !properties)
        return E_POINTER;

    properties->cBuffers = std::max<LONG>(properties->cBuffers, 4);
    properties->cbBuffer = std::max<LONG>(properties->cbBuffer, kOutputBufferBytes);
    properties->cbAlign = std::max<LONG>(properties->cbAlign, 1);

    ALLOCATOR_PROPERTIES actual{};
    const HRESULT hr = allocator->SetProperties(properties, &actual);
    if (FAILED(hr))
        return hr;
    return actual.cbBuffer >= properties->cbBuffer ? S_OK : E_FAIL;
}

HRESULT CLameMP3Decoder::StartStreaming()
{
    return ResetDecoder();
}

HRESULT CLameMP3Decoder::StopStreaming()
{
    return S_OK;
}

HRESULT CLameMP3Decoder::Transform(IMediaSample* input, IMediaSample* output)
{
    if (!input || !output || !decoder_)
        return E_POINTER;

    BYTE* compressed = nullptr;
    BYTE* destination = nullptr;
    HRESULT hr = input->GetPointer(&compressed);
    if (FAILED(hr))
        return hr;
    hr = output->GetPointer(&destination);
    if (FAILED(hr))
        return hr;

    const LONG compressed_bytes = input->GetActualDataLength();
    const LONG capacity = output->GetSize();
    LONG written = 0;
    bool supplied_input = false;
    mp3data_struct info{};
    short left[1152]{};
    short right[1152]{};

    for (;;) {
        const unsigned char* bytes = supplied_input ? nullptr : compressed;
        const size_t count = supplied_input ? 0u : static_cast<size_t>(std::max<LONG>(compressed_bytes, 0));
        supplied_input = true;

        const int samples = hip_decode1_headers(
            decoder_, const_cast<unsigned char*>(bytes), count, left, right, &info);

        if (samples < 0)
            return VFW_E_SAMPLE_REJECTED;
        if (samples == 0)
            break;

        if (info.header_parsed) {
            if (info.samplerate > 0)
                sample_rate_ = info.samplerate;
            if (info.stereo == 1 || info.stereo == 2)
                channels_ = static_cast<WORD>(info.stereo);
        }

        const LONG frame_bytes = samples * channels_ * static_cast<LONG>(sizeof(short));
        if (written + frame_bytes > capacity)
            return VFW_E_BUFFER_OVERFLOW;

        auto* out = reinterpret_cast<short*>(destination + written);
        if (channels_ == 1) {
            std::copy(left, left + samples, out);
        } else {
            for (int i = 0; i < samples; ++i) {
                *out++ = left[i];
                *out++ = right[i];
            }
        }
        written += frame_bytes;
    }

    output->SetActualDataLength(written);
    output->SetSyncPoint(TRUE);
    output->SetDiscontinuity(input->IsDiscontinuity() == S_OK);
    output->SetPreroll(FALSE);

    REFERENCE_TIME input_start = 0;
    REFERENCE_TIME input_stop = 0;
    if (input->GetTime(&input_start, &input_stop) == S_OK) {
        next_time_ = input_start;
        have_next_time_ = true;
    }

    if (written > 0 && sample_rate_ > 0 && channels_ > 0) {
        const LONGLONG samples_per_channel = written / (channels_ * static_cast<LONG>(sizeof(short)));
        const REFERENCE_TIME duration = samples_per_channel * kUnitsPerSecond / sample_rate_;
        if (!have_next_time_) {
            next_time_ = 0;
            have_next_time_ = true;
        }
        REFERENCE_TIME stop = next_time_ + duration;
        output->SetTime(&next_time_, &stop);
        next_time_ = stop;
    } else {
        output->SetTime(nullptr, nullptr);
    }

    return S_OK;
}
