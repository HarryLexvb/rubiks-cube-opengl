# Provenance of `src/solver/` (evidence, not legal advice)

Date of the analysis: 2026-12-13. This review identifies which files of `src/solver/` come from the upstream the README names, and from
which upstream revision. The source snapshot available for this analysis had no earlier commit history and the starting point was not recorded, so
this document only states what can be **deduced from the upstream repository**, and what cannot.

## Upstream

* Repository: https://github.com/muodov/kociemba (Python package with a C implementation of Herbert Kociemba's two-phase
  algorithm; `LICENSE` = GNU GPL v2; README: "two equivalent implementations (in C and Python) of Herbert Kociemba's two-phase
  algorithm"). Cloned on 2026-12-13: HEAD `e2690493b43921732960cd5eeee2b1ee91922a7b` (2022-02-01), 114 commits.
* The C files live in `kociemba/ckociemba/` (15 files). They carry **no per-file copyright or license header**; the license
  is the repository's `LICENSE` (GPL-2.0). That is why this project is distributed under GPL-2.0 (`LICENSE`).
* Kociemba's own algorithm and reference implementations (Java, `kociemba.org`) are the conceptual origin; their license was
  not examined here.

## Method

For each of our files with an upstream counterpart (same base name, `.c` to `.cpp`), whitespace-normalised non-empty lines were
compared with `difflib.SequenceMatcher` against the file at upstream HEAD and at **every upstream revision that touched it**; the
table gives the best ratio and the revision where it occurs. A ratio is a similarity measure of line sequences, **not proof of
derivation or of the starting commit**: our files were ported to C++ (`.cpp`), reformatted (clang-format), extended with error
handling, cancellation, `std::atomic` and failure-injection hooks, so line-level similarity of the C++ versions is expected to be
lower than for the headers. Raw data: `docs/solver_provenance_similarity.json`.

| Our file | Upstream counterpart | Normalised lines (ours / upstream HEAD) | Similarity to upstream HEAD | Best similarity over upstream history | Reading |
| --- | --- | --- | --- | --- | --- |
| `src/solver/color.h` | `ckociemba/include/color.h` | 6 / 6 | 0.67 | 0.67 (`818bd71`, 2015-12-23) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/coordcube.cpp` | `ckociemba/coordcube.c` | 420 / 342 | 0.71 | 0.71 (`418c37b`, 2018-03-18) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/coordcube.h` | `ckociemba/include/coordcube.h` | 89 / 86 | 0.79 | 0.79 (`418c37b`, 2018-03-18) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/corner.h` | `ckociemba/include/corner.h` | 6 / 8 | 0.57 | 0.57 (`818bd71`, 2015-12-23) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/cubiecube.cpp` | `ckociemba/cubiecube.c` | 571 / 631 | 0.61 | 0.61 (`418c37b`, 2018-03-18) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/cubiecube.h` | `ckociemba/include/cubiecube.h` | 62 / 58 | 0.92 | 0.95 (`d339135`, 2016-01-09) | close to upstream (same structure and most lines) |
| `src/solver/edge.h` | `ckociemba/include/edge.h` | 6 / 8 | 0.57 | 0.57 (`818bd71`, 2015-12-23) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/facecube.cpp` | `ckociemba/facecube.c` | 113 / 117 | 0.68 | 0.68 (`418c37b`, 2018-03-18) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/facecube.h` | `ckociemba/include/facecube.h` | 31 / 31 | 0.97 | 0.97 (`81077a4`, 2016-01-09) | close to upstream (same structure and most lines) |
| `src/solver/facelet.h` | `ckociemba/include/facelet.h` | 91 / 38 | 0.54 | 0.54 (`818bd71`, 2015-12-23) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/prunetable_helpers.cpp` | `ckociemba/prunetable_helpers.c` | 169 / 71 | 0.17 | 0.17 (`418c37b`, 2018-03-18) | substantially rewritten or extended: only fragments match |
| `src/solver/prunetable_helpers.h` | `ckociemba/include/prunetable_helpers.h` | 28 / 18 | 0.13 | 0.13 (`418c37b`, 2018-03-18) | substantially rewritten or extended: only fragments match |
| `src/solver/search.cpp` | `ckociemba/search.c` | 425 / 300 | 0.63 | 0.63 (`418c37b`, 2018-03-18) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/search.h` | `ckociemba/include/search.h` | 96 / 56 | 0.57 | 0.58 (`4b8000f`, 2015-12-27) | derived (same functions and structure, modified / ported to C++) |
| `src/solver/solve.cpp` | `ckociemba/solve.c` | 185 / 30 | 0.06 | 0.06 (`4b8000f`, 2015-12-27) | substantially rewritten or extended: only fragments match |

## Files without an upstream counterpart

`core_memory.{h,cpp}` (allocation policy with failure injection), `cubestate.cpp`, `facelet_model.{h,cpp}`, `random.cpp` and
`core_api/*.h` have no counterpart in `ckociemba/`. `random.cpp` and `facelet_model.*` were rewritten/extracted during this
work (generator `cube::ScrambleGenerator`; the face-turn tables in `facelet_model.cpp` were moved from the former `random.cpp`,
whose own origin is **not** established by this analysis). Who wrote `core_memory.*`, `cubestate.cpp` and the cancellation/time-limit additions in `solve.cpp` is not established by
this analysis (no history); they have no upstream counterpart to compare with.

## Conclusions that the evidence supports

1. The solver files with an upstream counterpart share structure, function names and a large part of the code with
   `muodov/kociemba`'s C implementation; the GPL-2.0 license of the project is consistent with that and is kept.
2. `prunetable_helpers.*` and `solve.cpp` differ strongly from upstream HEAD and from every upstream revision (best ratios 0.06
   to 0.17): they were extended or rewritten (cache format/versioning, UTF-8 file layer, cancellation, time limits).
3. Several different upstream revisions give the best match for different files (2015-12-23, 2015-12-27, 2016-01-09,
   2018-03-18). **No single upstream commit can be named as the starting point from this evidence**, and none is claimed.

## Historical attribution limits

The exact upstream commit or release from which this adaptation began is unknown. The former `random.cpp` face-turn tables
are no longer in the current source tree, and their origin cannot be established from the available history. The project
credits `muodov/kociemba` for the adapted solver and keeps the GPL-2.0 license without claiming a more precise provenance
than the evidence supports.
