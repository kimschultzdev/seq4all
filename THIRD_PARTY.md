# Third-party components

| Component | Used for | Where | Licence |
|--|--|--|--|
| [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal | the FM-1 firmware platform (git submodule) | `base/` | MPL-2.0, see `base/LICENSING.md` |
| SDL2 (Sam Lantinga and contributors) | the R36 and macOS app | system SDL2; headers + aarch64 library to link against in `r36/cross/` | zlib licence (`r36/cross/LICENSE-SDL2.txt`) |
| stb_truetype, stb_image_write (Sean Barrett) | fonts, screenshots | `r36/third_party/` | public domain or MIT |
| VST3 C API (Steinberg Media Technologies) | the VST3 plug-in | `r36/third_party/vst3_c_api.h` | BSD 3-clause (`r36/platform/licenses/vst3-c-api-BSD.txt`) |
| Barlow font (Jeremy Tribby) | text in the R36 app | `r36/assets/fonts/` | SIL Open Font License 1.1 |

seq4all is not made by or affiliated with M-VAVE.
