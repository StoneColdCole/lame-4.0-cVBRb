#pragma once

#include <streams.h>
#include "lame.h"

extern const CLSID CLSID_LameMP3Decoder;

class CLameMP3Decoder final : public CTransformFilter
{
public:
    static CUnknown* WINAPI CreateInstance(LPUNKNOWN punk, HRESULT* phr);

    CLameMP3Decoder(LPUNKNOWN punk, HRESULT* phr);
    ~CLameMP3Decoder() override;

    HRESULT CheckInputType(const CMediaType* mtIn) override;
    HRESULT CheckTransform(const CMediaType* mtIn, const CMediaType* mtOut) override;
    HRESULT GetMediaType(int position, CMediaType* mtOut) override;
    HRESULT DecideBufferSize(IMemAllocator* allocator, ALLOCATOR_PROPERTIES* properties) override;
    HRESULT Transform(IMediaSample* input, IMediaSample* output) override;

    HRESULT StartStreaming() override;
    HRESULT StopStreaming() override;

private:
    HRESULT ResetDecoder();
    HRESULT ReadInputFormat(const CMediaType& mt, LONG& rate, WORD& channels) const;
    HRESULT ConfigurePcmType(CMediaType* mtOut, LONG rate, WORD channels) const;

    hip_t decoder_;
    LONG sample_rate_;
    WORD channels_;
    REFERENCE_TIME next_time_;
    bool have_next_time_;
};
