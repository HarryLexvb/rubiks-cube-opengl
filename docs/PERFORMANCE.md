# Performance

All numbers on this page were measured on one machine, in one session, with the commands shown. Nothing here is
extrapolated. There are **no Linux benchmark numbers**; Linux CI validates the build and renderer but does not collect performance measurements.

The page has two parts. **Historical measurements** (everything from "Hardware and toolchain" down to "Caveats") were taken
with an earlier version of the solver benchmark whose driver was not kept and whose scramble corpus (`rand()`-based
`scramble_seed(12345)`) can no longer be regenerated: they are kept as a record and must not be compared number-for-number
with the new run. **Reproducible measurements** (the last section) come from `tools/solver_bench.cpp`, which is in the
repository, with a printed corpus id.

## Hardware and toolchain

| Item | Value |
| --- | --- |
| CPU | AMD Ryzen 7 7730U with Radeon Graphics (8 cores / 16 threads, laptop part) |
| GPU | AMD Radeon(TM) Graphics (the integrated GPU of that APU), driver 31.0.21925.1001 |
| RAM | 7.4 GB visible to Windows (shared with the integrated GPU) |
| OS | Windows 11 Home 10.0.26200 (laptop on AC power; no other tuning, no pinned clocks) |
| Compiler | TDM-GCC 10.3.0 (MinGW), CMake `Release` = `-O3`, MinGW Makefiles |
| Display | 1920x1200 panel; the application window is its default 1100x720 |

The build used for the measurements was made from a snapshot copy of the source tree (so concurrent edits could not
disturb it): `cmake -S <copy> -B <build> -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF`.

## Methodology

* **Renderer:** `RubikCube.exe --bench` draws 30 warm-up frames and then 300 measured frames of a fixed scene
  (`src/app/bench.cpp`). Each frame is timed with an OpenGL `GL_TIME_ELAPSED` query around the scene draw, so the
  figure is **GPU time of the scene** in milliseconds. It does not include v-sync, buffer swap, the ImGui HUD or CPU-side
  logic. The program prints mean, median and 95th percentile over the 300 frames.
* Every configuration was run **5 times** (5 separate processes). The tables report the **median of the 5 runs** for
  each statistic, with the min-max range of the 5 runs in parentheses.
* **Solver (historical driver, not in the repository):** a throwaway C++ driver linked the built `cubecore` library, called
  `warm_up_solver()` once, and then timed `solve_cube(facelets, 5)` with `std::chrono::steady_clock` for each scramble.
  Scrambles were generated with the old `rand()`-based `scramble_seed(12345)` + `scramble(n)` (random faces, never the
  same face twice in a row) applied to a `cube::CubeState`. 1000 scrambles per run. That generator was replaced by
  `cube::ScrambleGenerator`, so this corpus is gone.
  Times are wall-clock for a single solve on one thread, tables already loaded.
* **Memory:** peak working set from `GetProcessMemoryInfo` (`PeakWorkingSetSize`) at process exit.

## Renderer (GPU time per frame, 1100x720)

Defaults of `--bench`: MSAA 4x, shadows on, soft shadows on, sky on, bloom 0.35.

| Configuration | Command (after `RubikCube.exe`) | Mean ms | Median ms | p95 ms |
| --- | --- | --- | --- | --- |
| Default | `--bench` | 5.01 (4.90-5.42) | 4.79 (4.74-5.35) | 5.69 (5.39-6.35) |
| No shadows | `--bench --no-shadows` | 2.94 (2.93-3.15) | 2.82 (2.81-3.01) | 3.41 (3.40-4.08) |
| No sky | `--bench --no-sky` | 4.78 (4.73-5.42) | 4.58 (4.57-5.27) | 5.34 (5.20-6.44) |
| No shadows, no sky | `--bench --no-shadows --no-sky` | 3.21 (2.85-3.43) | 3.08 (2.73-3.31) | 4.00 (3.37-4.36) |
| Bloom off | `--bench --bloom 0` | 2.65 (2.64-2.66) | 2.62 (2.60-2.63) | 2.77 (2.74-2.80) |
| Hard shadows | `--bench --soft 0` | 4.20 (4.15-4.25) | 4.08 (4.08-4.10) | 4.67 (4.62-4.73) |
| MSAA off | `--bench --msaa 0` | 4.77 (4.76-5.10) | 4.62 (4.60-5.05) | 5.33 (5.23-6.20) |
| MSAA 4x | `--bench --msaa 4` | 5.00 (4.91-5.42) | 4.76 (4.73-5.32) | 5.54 (5.36-6.49) |
| MSAA 8x | `--bench --msaa 8` | 5.16 (5.15-5.23) | 5.01 (5.00-5.05) | 5.67 (5.65-5.83) |

Notes on the settings (from the code): `--msaa N` sets both the window's multisample hint and the sample count of the
HDR framebuffer (`Renderer::setSamples`), clamped to what the GPU supports; `--bloom V` sets the bloom strength
(default 0.35 in this scene); `--soft 0|1` toggles Poisson-filtered soft shadows.

What the data shows: on this integrated GPU the default scene costs about 5 ms of GPU time (about 200 frames per second
of GPU headroom, ignoring v-sync and CPU work). The two largest single costs are the bloom pass (about 2.4 ms) and
the omnidirectional shadow maps (about 2 ms); soft filtering adds about 0.8 ms; MSAA 4x adds only about 0.2 ms over
MSAA off. Differences below roughly 0.3 ms (for example "no sky") are within the run-to-run spread and should not be
over-interpreted. The "no shadows, no sky" row being slower than "no shadows" alone is noise, not a real effect.

## Solver (Kociemba two-phase, `solve_cube`, 5 s limit)

| Measurement | Result |
| --- | --- |
| Solve time, 1000 random scrambles (60 moves each), 3 runs | median 6.8 ms (6.76-6.84), mean about 10.5 ms, p95 about 33 ms (32.2-34.0), max 89-91 ms |
| Solve length (moves), same runs | mean 20.80, median 21, p95 22, min 17, max 22 |
| Length histogram (one run) | 17: 1, 18: 10, 19: 63, 20: 207, 21: 552, 22: 167 |
| Failures / timeouts | 0 of 3000 |
| 25-move scrambles, 1000 each, 2 runs | median 6.4 ms and 9.4 ms; p95 31 ms and 56 ms; max 102 ms and 186 ms |
| Cold table generation (no cache directory) | median 453 ms (449-455), 5 runs |
| Table load from a valid cache | median 110 ms (101-122), 5 runs |
| Cache size on disk | 12 files, 4.4 MB in total (largest 0.73 MB) |
| Peak working set of a process that only loads the tables | 3.9 MB before, 8.2 MB after (about 4.3 MB of tables) |
| 2x2 optimal solver: BFS table build (3,674,160 positions, depth 11) | median 151 ms (123-159), 5 runs |
| Peak working set of the 2x2 table build | 28.6 MB |

Commands used by the driver (Windows, from the build directory): `drv warm <cachedir>` (delete `<cachedir>` first for the
cold case), `drv solve <cachedir> 1000 60`, `drv 2x2`.

The solver returns the first solution it finds within its depth limit (it does not keep searching for a shorter one),
which is consistent with lengths clustering at 20-22 moves. The p95 and max are the numbers that matter for
responsiveness, and they are far below the 5 s limit. Solving always runs on a
worker thread, so these times never block rendering.

## Caveats

* One laptop, one operating system, one compiler (TDM-GCC 10.3 `-O3`). MSVC, Clang and Linux builds were not measured.
* Integrated GPU: a discrete GPU will have different ratios between the passes. Timer queries measure GPU time only;
  this is not an end-to-end frame rate and says nothing about v-sync or input latency.
* A laptop on a shared, thermally managed power budget: expect a few percent of drift between runs. The two 25-move
  solver runs differed by 50 percent in median time, so a background process probably interfered with the second one;
  I report both rather than discarding the slow one. The 60-move runs agreed within 1 percent.
* Solver times depend on the random scrambles (fixed seed 12345 here); 1000 scrambles give stable medians but the max
  is a single worst case.
* Cold-generation time includes writing the 12 cache files.
* The historical driver lived outside the repository; the reproducible driver (`solver_bench`) is described below.

## Reproducible measurements (`solver_bench`, `RubikCube --bench`)

Run on 2026-12-13 on the same machine as above (AMD Ryzen 7 7730U, integrated AMD Radeon, Windows 11 10.0.26300, laptop
on AC power, no tuning, other programs open). Two toolchains, both `Release`, both built from this repository's source
with the pinned dependencies: TDM-GCC 10.3.0 (MinGW Makefiles; CMake's default `Release` flags, `-O3 -DNDEBUG`) and
MSVC 19.44 (Visual Studio 2022 generator; CMake's default `Release` flags, `/O2 /Ob2 /DNDEBUG`, static runtime `/MT`). The raw local outputs are not versioned; regenerate them with the
commands below. **These numbers are not comparable one-to-one with the historical tables above**: the scramble corpus
is different (new generator) and so are the dependency versions.

Commands (cache messages go to stderr; the tool uses a private temporary cache, never your `cache/`):

```
solver_bench info
solver_bench warmup --runs 5
solver_bench solve --count 1000 --moves 60 --seed 12345      # 3 repetitions
solver_bench solve --count 1000 --moves 25 --seed 777
solver_bench 2x2 --runs 5
RubikCube --bench                                              # 3 repetitions, 4x MSAA defaults
```

Corpus ids (FNV-1a over the scramble text) make a corpus checkable: `seed=12345 count=1000 moves=60` is
`90d75ba44f6d921a`, `seed=777 count=1000 moves=25` is `da8a5f9599288e34`. They are identical on both compilers, as the
generator is platform-independent. Every solution is checked by applying it to the scramble; all 1000 of each corpus were
solved and verified (0 failures, 0 time-outs at the 5 s limit).

### Solver, CPU, 1000 random cubes (60-move scrambles, seed 12345), three runs

| Toolchain | Median wall (ms) | Mean wall (ms) | p95 wall (ms) | Max wall (ms) | Solution length median / mean / max |
| --- | --- | --- | --- | --- | --- |
| TDM-GCC 10.3 | 6.73 / 6.74 / 6.80 | 9.88 / 9.86 / 9.90 | 31.9-32.0 | 66.2-68.2 | 21 / 20.73 / 22 |
| MSVC 19.44 | 6.89 / 6.91 / 6.99 | 10.08 / 10.12 / 10.21 | 32.4-33.1 | 67.5-71.4 | 21 / 20.73 / 22 |

(three values = the three runs). The 25-move corpus (seed 777) gave a median of 5.96 ms (GCC) and 5.87 ms (MSVC) and a
mean of 9.38 / 9.31 ms. The solution length distribution is identical on both compilers (the algorithm is deterministic),
17 to 22 moves.

### Initialisation (outside the timed search)

| Toolchain | Cold table generation, median wall (ms) | Load from cache, median wall (ms) | Cache size |
| --- | --- | --- | --- |
| TDM-GCC 10.3 | 433.8 | 9.3 | 12 files, 4 369 199 bytes |
| MSVC 19.44 | 369.5 | 11.6 | 12 files, 4 369 199 bytes |

(5 runs each.) Thread CPU time is also printed, but on Windows `GetThreadTimes` only advances in ~15.6 ms ticks, so only
totals/means over many operations mean something; per-operation CPU percentiles are not reported for that reason.

### 2x2 optimal solver (BFS table over all 3 674 160 positions, depth 11)

Table build, median wall of 5 runs: 174.8 ms (GCC), 178.2 ms (MSVC). Positions reached and the depth histogram are the
same on both (`0:1 1:9 2:54 3:321 4:1847 5:9992 6:50136 7:227536 8:870072 9:1887748 10:623800 11:2644`), which is also
checked by the test suite against the published 2x2x2 distribution (3 674 160 positions, diameter 11).

### Renderer, GPU time per frame (`--bench`, defaults, 1100x720, 300 frames, three runs)

| Build | Mean (ms) | Median (ms) | p95 (ms) |
| --- | --- | --- | --- |
| TDM-GCC 10.3 | 5.02-5.08 | 4.86-4.90 | 5.51-5.74 |
| MSVC 19.44 | 5.03-5.11 | 4.87-4.93 | 5.53-5.89 |

The GPU time does not depend on the compiler (differences are within the run-to-run drift). Only the default
configuration was re-measured; the option sweep in the historical table above was not repeated.

Not measured: Linux, Clang, discrete GPUs, other CPUs, Debug builds.
