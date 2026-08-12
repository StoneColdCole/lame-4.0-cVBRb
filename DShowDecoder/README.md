# LAME DirectShow MP3 Decoder

`DShowDecoder/` contains the DirectShow MP3 decoder used in the current Windows codec work.

The intended filter name is:

`lame.ax`

## Scope

This is a **decoder**, not an encoder. cVBRb is an encoder-side mode, so the decoder does not expose cVBRb encoding controls such as strict minimum bitrate or bitrate boost.

The decoder is intended to accept MP3 input and output PCM audio through DirectShow. Its presence beside the cVBRb encoder source does not imply that it implements a separate cVBRb encoding path.

## Backend

The decoder project uses the mpg123/MP3 decoding support present in the source tree. The required Windows mpg123 library files are retained under the Visual Studio tree because they are part of the current decoder build setup.

## Building

The Visual Studio project is:

`vc_solution/vs2019_lame_dshow_decoder.vcxproj`

See `BUILD-README.txt` in the repository root for the existing build and registration notes.

## Licensing

Refer to the repository-level `COPYING`, `LICENSE`, third-party notices for mpg123 where applicable, and the notices in the individual source files.
