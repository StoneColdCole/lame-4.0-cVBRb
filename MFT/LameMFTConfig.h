#pragma once
#include <windows.h>

// Public configuration attributes for the LAME cVBRb Media Foundation encoder.
//
// LAME_MFT_ATTR_MODE (UINT32)
//   0 = CBR
//   1 = normal LAME VBR
//   2 = cVBRb (LAME VBR plus strict-min/bitrate-boost controls)
//
// LAME_MFT_ATTR_BITRATE (UINT32)
//   CBR bitrate in bits per second. Default: 192000.
//
// LAME_MFT_ATTR_VBR_QUALITY (UINT32)
//   LAME VBR quality 0..9 (0 = highest). Default: 0.
//
// LAME_MFT_ATTR_VBR_MIN_BITRATE (UINT32)
//   Minimum VBR bitrate in bits per second. Default: 192000 for cVBRb.
//
// LAME_MFT_ATTR_VBR_HARD_MIN (UINT32)
//   0/1. Strictly enforce the VBR minimum. Default: 1.
//
// LAME_MFT_ATTR_BITRATE_BOOST (UINT32)
//   cVBRb bitrate boost 0..3. Default: 2.

// {0CAEA78F-8C85-4BA9-B040-965089B22F01}
inline constexpr GUID LAME_MFT_ATTR_MODE =
{ 0x0caea78f, 0x8c85, 0x4ba9, { 0xb0, 0x40, 0x96, 0x50, 0x89, 0xb2, 0x2f, 0x01 } };

// {0CAEA78F-8C85-4BA9-B040-965089B22F02}
inline constexpr GUID LAME_MFT_ATTR_BITRATE =
{ 0x0caea78f, 0x8c85, 0x4ba9, { 0xb0, 0x40, 0x96, 0x50, 0x89, 0xb2, 0x2f, 0x02 } };

// {0CAEA78F-8C85-4BA9-B040-965089B22F03}
inline constexpr GUID LAME_MFT_ATTR_VBR_QUALITY =
{ 0x0caea78f, 0x8c85, 0x4ba9, { 0xb0, 0x40, 0x96, 0x50, 0x89, 0xb2, 0x2f, 0x03 } };

// {0CAEA78F-8C85-4BA9-B040-965089B22F04}
inline constexpr GUID LAME_MFT_ATTR_VBR_MIN_BITRATE =
{ 0x0caea78f, 0x8c85, 0x4ba9, { 0xb0, 0x40, 0x96, 0x50, 0x89, 0xb2, 0x2f, 0x04 } };

// {0CAEA78F-8C85-4BA9-B040-965089B22F05}
inline constexpr GUID LAME_MFT_ATTR_VBR_HARD_MIN =
{ 0x0caea78f, 0x8c85, 0x4ba9, { 0xb0, 0x40, 0x96, 0x50, 0x89, 0xb2, 0x2f, 0x05 } };

// {0CAEA78F-8C85-4BA9-B040-965089B22F06}
inline constexpr GUID LAME_MFT_ATTR_BITRATE_BOOST =
{ 0x0caea78f, 0x8c85, 0x4ba9, { 0xb0, 0x40, 0x96, 0x50, 0x89, 0xb2, 0x2f, 0x06 } };


// LAME_MFT_ATTR_LAMETAG_FRAME (BLOB)
//   Available after MFT_MESSAGE_COMMAND_DRAIN has flushed the encoder.
//   Contains the final Xing/LAME tag frame returned by lame_get_lametag_frame().
//   A file-writing host should overwrite the placeholder first MPEG frame with
//   this blob before closing a raw VBR/cVBRb MP3 file.

// {0CAEA78F-8C85-4BA9-B040-965089B22F07}
inline constexpr GUID LAME_MFT_ATTR_LAMETAG_FRAME =
{ 0x0caea78f, 0x8c85, 0x4ba9, { 0xb0, 0x40, 0x96, 0x50, 0x89, 0xb2, 0x2f, 0x07 } };

enum : UINT32 {
    LAME_MFT_MODE_CBR   = 0,
    LAME_MFT_MODE_VBR   = 1,
    LAME_MFT_MODE_CVBRB = 2
};
