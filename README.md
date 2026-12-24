# Lumagraft

A generative video synthesizer for the M-VAVE FM-1. It sends its picture to a computer as a USB camera (UVC).

Status: just started from fm1-base's template, on the same base as Rasterbloom (fm1-base's and felucca-bsp's
rasterbloom branch: the USB camera, the second core). What it draws, and how it is played, are still being decided.

## Build

```sh
git submodule update --init --recursive
./build.sh --host                     # host simulator (a C compiler is enough)
./test.sh                             # the host simulator, every script in app/tests
./build.sh --web                      # browser emulator (Emscripten)
./serve.sh                            # the emulator on http://localhost:8000/
./build.sh                            # device package (JieLi toolchain + AC79 SDK)
./install.sh                          # build it and install it on an FM-1 over USB (--no-build: the last build)
./install.sh --info                   # the connected FM-1's identity only
```

## Licence

GPL-3.0-only (see LICENSE). Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0) and
felucca-bsp. Files taken from fm1-base's template keep their MPL-2.0 notices.
