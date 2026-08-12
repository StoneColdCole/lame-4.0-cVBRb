# LAME cVBRb Media Foundation Encoder

`MFT/` contains the Windows Media Foundation Transform (MFT) MP3 encoder for this source tree.

Unlike the older DirectShow encoder and ACM components, this MFT has been developed with explicit **cVBRb** support.

## Modes

The public configuration interface in `LameMFTConfig.h` defines three encoder modes:

- `LAME_MFT_MODE_CBR` — constant bitrate
- `LAME_MFT_MODE_VBR` — normal LAME VBR
- `LAME_MFT_MODE_CVBRB` — cVBRb

The exposed attributes include bitrate, VBR quality, minimum VBR bitrate, strict-minimum behaviour and bitrate boost.

## cVBRb controls

The cVBRb-specific configuration includes:

- minimum VBR bitrate
- strict VBR minimum enforcement
- bitrate boost levels 0–3

See `LameMFTConfig.h` for the public GUIDs and values used to configure the transform.

## LAME tag handling

For raw VBR/cVBRb MP3 output, the MFT exposes the final Xing/LAME tag frame after the encoder is drained. A file-writing host can use this frame to replace the placeholder first MPEG frame before closing the output file.

See `LAME_MFT_ATTR_LAMETAG_FRAME` in `LameMFTConfig.h`.

## Building

The Visual Studio project is:

`vc_solution/vs2019_lame_mft.vcxproj`

A convenience build script is also included at:

`build-mft-x64.cmd`

The script reflects the original development path and may need its `ROOT` variable adjusted when the repository is cloned elsewhere.

## Output

The MFT registers as a LAME cVBRb MP3 encoder and is intended for Windows Media Foundation applications.

## Licensing

This component is part of the wider LAME source tree in this repository. Refer to the repository-level `COPYING`, `LICENSE`, and individual source-file notices for the applicable licensing information.
