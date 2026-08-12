# LAME ACM Codec

This directory contains the Windows Audio Compression Manager (ACM) codec included with this LAME 4.0 cVBRb source tree.

## Status in this repository

The ACM source in this tree contains later compatibility and stream-handling work compared with the historical upstream ACM source, including support for additional Windows PCM input representations and revised stream/flush handling.

The ACM codec is intentionally retained as a **legacy compatibility front end**. Its exposed encoding modes remain the ACM codec's existing CBR/ABR-oriented modes. cVBRb, strict minimum bitrate control and bitrate boost are deliberately not exposed through ACM because many older ACM applications only enumerate standard codec formats and do not present codec-specific configuration controls.

For the full cVBRb feature set, use the command-line encoder, `libmp3lame`, or the Media Foundation Transform under `MFT/`. This separation is intentional rather than an indication that ACM cVBRb support is pending.

The modified ACM implementation is contained primarily in:

- `ACM.cpp`
- `ACMStream.cpp`
- `ACMStream.h`

The accompanying `acm.rc` and `lameACM.def` files contain the corresponding Windows resource/export compatibility changes used by this version.

## Visual Studio build

The ACM project is:

`vc_solution/vs2019_lame_acm.vcxproj`

It references the ACM sources in this directory and links against the repository's `libmp3lame` project.

The repository's current Visual Studio project/toolset configuration is retained. Older local project files used while developing or testing the ACM changes are not included here when they only differ by machine/toolset or runtime-library settings.

## Licensing

The original source notices remain in place. See the repository-level `COPYING` and `LICENSE` files and the notices within the individual ACM source files for the applicable terms.
