# Bundled dependencies

Third-party files copied into the repository so that the project builds without extra setup.
Provenance was checked against the official sources on 2026-12-13 (details in `docs/DEPENDENCIES.md`); whatever
could not be verified is marked as pending.

GLFW, GLM and Dear ImGui are **not** here: CMake downloads them at configure time (`FetchContent`, pinned to exact commits:
GLFW 3.5.1, GLM 1.0.3, Dear ImGui v1.93.1; see `CMakeLists.txt` and `docs/DEPENDENCIES.md`).

## `glad_gen/` - OpenGL loader

| Item | Value (according to `glad_gen/include/glad/gl.h`) |
| --- | --- |
| Generator | glad 2.0.8 (Dav1dde/glad, `glad2` package from PyPI) |
| Generation date | "Fri Nov 20 00:07:21 2026", according to the clock of the machine that generated it |
| Specification / API | `gl`, `core` profile 3.3 |
| Extensions | **1**: `GL_ARB_debug_output` (`--extensions GL_ARB_debug_output`; the loader includes no other) |
| Options | `HEADER_ONLY = False`, `LOADER = False`, `MX = False`, `ON_DEMAND = False`, `ALIAS = False`, `DEBUG = False` |
| Command line | `--api='gl:core=3.3' --extensions='GL_ARB_debug_output' c` |
| License (SPDX identifier of `gl.h` and `gl.c`) | `(WTFPL OR CC0-1.0) AND Apache-2.0` |

`KHR/khrplatform.h` is a Khronos Group file (header: "Copyright (c) 2008-2018 The Khronos Group Inc.",
with an MIT-style permissive license included in the file itself). The header says the master copy lives in
the `KhronosGroup/EGL-Registry` repository; the exact version/commit is not recorded.

**Verified reproducible:** regenerating with glad2 2.0.8 (the latest release) gives `include/glad/gl.h` (except the
generation-timestamp line), `src/gl.c` and `include/KHR/khrplatform.h` byte-for-byte equal to the files here
(checked 2026-12-13; `khrplatform.h` is downloaded by the generator from the Khronos EGL-Registry at generation time).

To regenerate it:

```
pip install glad2==2.0.8
python -m glad --api "gl:core=3.3" --extensions GL_ARB_debug_output --out-path third_party/glad_gen c
```

Note: `src/app/main.cpp` defines `GLAD_GL_IMPLEMENTATION` before including `glad/gl.h`. With `HEADER_ONLY = False`
that macro does nothing (the implementation lives in `glad_gen/src/gl.c`); it is left as is so the integration is not touched.

## `stb_inc/stb/stb_image.h` - image loading

| Item | Value (according to the file itself) |
| --- | --- |
| Version | `stb_image - v2.34` (first line of the file) |
| Origin | [nothings/stb](https://github.com/nothings/stb). **Byte-identical to commit `21866938dc8288aec83f31bb02e655a0d3847cd7`** (the `master` HEAD on 2026-12-13; compared with the official raw file, SHA-256 `dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020`) |
| License | Dual license, your choice (end of the file): **MIT** or **public domain (Unlicense)** |
| Implementation | Defined in a single unit: `stb_impl.cpp` (`#define STB_IMAGE_IMPLEMENTATION`) |

To update, take the file from a newer commit of `nothings/stb` and record that commit here.

## `stb_inc/stb/stb_image_write.h` - image writing (screenshots, F12 key)

| Item | Value (according to the file itself) |
| --- | --- |
| Version | `stb_image_write - v1.19` (first line of the file) |
| Origin | [nothings/stb](https://github.com/nothings/stb). **Byte-identical to commit `21866938dc8288aec83f31bb02e655a0d3847cd7`** (compared with the official raw file, SHA-256 `5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b`) |
| License | **MIT** or **public domain (Unlicense)** (end of the file) |
| Implementation | Defined in `stb_impl.cpp` (`#define STB_IMAGE_WRITE_IMPLEMENTATION`) |

## Dear ImGui (HUD)

Not in the repository: CMake downloads it at configure time (`FetchContent`, commit `1ddd7ee13d12cf2663ca175141e38398fab39711` = tag `v1.93.1`) and builds `imgui` with the
GLFW and OpenGL3 backends as its own static library. MIT license.

## `licenses/` - license texts shipped with the package

Retrieved on 2026-12-13 from the official sources below, kept verbatim, installed into `licenses/` of the package (CMake `install`)
and checked byte-for-byte by `tests/test_package.cmake`.

| File | Official source | Covers |
| --- | --- | --- |
| `Apache-2.0.txt` | https://www.apache.org/licenses/LICENSE-2.0.txt | the `Apache-2.0` part of the glad SPDX expression (Khronos OpenGL specification data) |
| `glad-LICENSE.txt` | https://github.com/Dav1dde/glad, file `LICENSE` at `73db193f853e2ee079bf3ca8a64aa2eaf6459043` (tag of glad 2.0.8) | glad, the Khronos specifications (Apache-2.0) and the EGL headers |
| `stb-LICENSE.txt` | https://github.com/nothings/stb, file `LICENSE` at `21866938dc8288aec83f31bb02e655a0d3847cd7` | stb headers (MIT or public domain; the MIT option is the one chosen) |
| `khronos-khrplatform-NOTICE.txt` | the notice block of `KHR/khrplatform.h` (Khronos EGL-Registry `api/KHR/khrplatform.h`) | `KHR/khrplatform.h` |
