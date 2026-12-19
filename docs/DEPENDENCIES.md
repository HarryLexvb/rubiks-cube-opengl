# Dependencies

Dependencies are either pinned by a full commit in `CMakeLists.txt` or bundled under `third_party/`. The first configure downloads the fetched libraries. The build never selects a floating branch for them. The GLFW, GLM, Dear ImGui, and doctest versions below matched their official latest releases when checked on 2026-12-18; GLAD 2.0.8 matched the latest PyPI release, and the bundled stb revision matched upstream `master` on that date.

| Component | Use | Version / revision | Source |
| --- | --- | --- | --- |
| GLFW | Window, input, OpenGL context | 3.5.1, `d9d6f0f1f967807ffade6598ea9a631ebaf37a56` | [glfw/glfw](https://github.com/glfw/glfw) |
| GLM | Matrices and vectors | 1.0.3, `8d1fd52e5ab5590e2c81768ace50c72bae28f2ed` | [g-truc/glm](https://github.com/g-truc/glm) |
| Dear ImGui | HUD, menu, tutorial | 1.93.1, `1ddd7ee13d12cf2663ca175141e38398fab39711` | [ocornut/imgui](https://github.com/ocornut/imgui) |
| doctest | Test framework only | 2.5.3, `2d0a9359a60c51affe2a9bebb1be1dca47868151` | [doctest/doctest](https://github.com/doctest/doctest) |
| GLAD 2 | OpenGL 3.3 loader, bundled generated C | Generator 2.0.8 | [Dav1dde/glad](https://github.com/Dav1dde/glad) |
| stb_image / stb_image_write | Texture loading / PNG output, bundled headers | `21866938dc8288aec83f31bb02e655a0d3847cd7` | [nothings/stb](https://github.com/nothings/stb) |

The 3x3 solver is adapted from [muodov/kociemba](https://github.com/muodov/kociemba). It is described separately in [solver provenance](SOLVER_PROVENANCE.md). Full license texts and package contents are in [third-party notices](../THIRD_PARTY_NOTICES.md) and `third_party/licenses/`.

## Reproducibility and updates

The CMake pins identify the source used by the build. The bundled GLAD output and stb headers can be regenerated or compared with their official sources using the commands and revisions in [third_party/README.md](../third_party/README.md). To update a dependency, change its pin, review its release notes and license, build both supported Windows toolchains, and run CTest and the real renderer verification. Linux needs a successful CI run before a new Linux compatibility claim can be made.

GLFW is patched at configure time on Windows for a foreign active window returned by `GetActiveWindow()` after input queues are attached. `cmake/PatchGlfwForeignActiveWindow.cmake` fails configuration if the expected code is absent. The patch can be skipped only with `CUBE_GLFW_HAS_FOREIGN_WINDOW_FIX=ON` when a future GLFW revision has an equivalent upstream fix. The `smoke_attached_input` test exercises this scenario.
