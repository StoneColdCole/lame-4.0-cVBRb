#include <windows.h>
#include <streams.h>
#include <uuids.h>

#include "DecoderFilter.h"

extern "C" BOOL WINAPI DllEntryPoint(HINSTANCE, ULONG, LPVOID);

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
 return DllEntryPoint(instance, reason, reserved);
}

namespace
{
const AMOVIESETUP_MEDIATYPE kInputTypes[] = {
    { &MEDIATYPE_Audio, &MEDIASUBTYPE_MPEG1AudioPayload },
    { &MEDIATYPE_Audio, &MEDIASUBTYPE_MPEG1Audio },
    { &MEDIATYPE_Audio, &MEDIASUBTYPE_MPEG1AudioPayload },
    { &MEDIATYPE_Audio, &MEDIASUBTYPE_MPEG2_AUDIO }
};

const AMOVIESETUP_MEDIATYPE kOutputTypes[] = {
    { &MEDIATYPE_Audio, &MEDIASUBTYPE_PCM }
};

const AMOVIESETUP_PIN kPins[] = {
    {
        L"Input", FALSE, FALSE, FALSE, FALSE,
        &CLSID_NULL, nullptr,
        static_cast<int>(sizeof(kInputTypes) / sizeof(kInputTypes[0])), kInputTypes
    },
    {
        L"Output", FALSE, TRUE, FALSE, FALSE,
        &CLSID_NULL, nullptr,
        static_cast<int>(sizeof(kOutputTypes) / sizeof(kOutputTypes[0])), kOutputTypes
    }
};

const AMOVIESETUP_FILTER kFilter = {
    &CLSID_LameMP3Decoder,
    L"LAME MP3 Decoder",
    MERIT_PREFERRED + 4,
    static_cast<int>(sizeof(kPins) / sizeof(kPins[0])),
    kPins
};
}

CFactoryTemplate g_Templates[] = {
    {
        L"LAME MP3 Decoder",
        &CLSID_LameMP3Decoder,
        CLameMP3Decoder::CreateInstance,
        nullptr,
        &kFilter
    }
};

int g_cTemplates = static_cast<int>(sizeof(g_Templates) / sizeof(g_Templates[0]));

STDAPI DllRegisterServer()
{
    return AMovieDllRegisterServer2(TRUE);
}

STDAPI DllUnregisterServer()
{
    return AMovieDllRegisterServer2(FALSE);
}
