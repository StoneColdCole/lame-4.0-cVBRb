# LAME DirectShow MP3 Encoder

`dshow/` contains the LAME DirectShow MP3 encoder source.

## cVBRb status

**This DirectShow encoder has not been patched to expose or use the cVBRb-specific controls added elsewhere in this source tree.**

Its presence in the LAME 4.0 cVBRb repository should therefore not be taken to mean that the DirectShow filter provides the cVBRb mode, strict-minimum control, or bitrate-boost interface.

The cVBRb-enabled encoder interfaces in this repository are the command-line/libmp3lame path and the newer Media Foundation encoder under `MFT/`.

## Windows build

The corresponding Visual Studio project is:

`vc_solution/vs2019_lame_dshow.vcxproj`

The intended filter name in the current Windows project layout is:

`lame_enc.ax`

See the repository-level `BUILD-README.txt` for the existing DirectShow build notes.

## Existing documentation

The original `dshow/README` file has been retained unchanged for historical/upstream information.

## Licensing

Refer to the repository-level `COPYING`, `LICENSE`, and the notices in the individual DirectShow source files.
