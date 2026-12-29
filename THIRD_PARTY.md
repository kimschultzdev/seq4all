# Third-party components

| Component | Used for | Where | Licence |
|--|--|--|--|
| [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal | the FM-1 firmware platform (git submodule) | `base/` | MPL-2.0, see `base/LICENSING.md` |
| SDL2 (Sam Lantinga and contributors) | the app on every system | inside the macOS, Windows, Android and Switch downloads; the system's own on Linux and handhelds, with headers and a library to link against in `r36/cross/` | zlib licence (`r36/cross/LICENSE-SDL2.txt`) |
| stb_truetype, stb_image_write (Sean Barrett) | fonts, screenshots | `r36/third_party/` | public domain or MIT |
| VST3 C API (Steinberg Media Technologies) | the VST3 plug-in | `r36/third_party/vst3_c_api.h` | BSD 3-clause (`r36/platform/licenses/vst3-c-api-BSD.txt`) |
| mingw-w64 runtime | the Windows downloads | linked in | see `r36/platform/licenses/mingw-w64.txt` |
| libnx, newlib, Mesa | the Switch download | linked in | ISC, BSD and MIT, see `r36/platform/licenses/` |
| Barlow font (Jeremy Tribby) | text in the app | `r36/assets/fonts/` | SIL Open Font License 1.1 |

VST is a trademark of Steinberg Media Technologies GmbH. seq4all is not made by or affiliated with Steinberg or M-VAVE.
