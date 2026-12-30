---
date: 2026-12-29
updated: 2026-12-29
type: task-list
status: active
scope: [mbstudio, mbsystem, qtui, processing, cartography]
related:
  - ../CHANGES-MB-Studio.md
  - ../project-review-and-workbench-roadmap.md
  - ../windows-port.md
  - ../workflow.md
---

# Task List: MB-System Feature Integration into MB-Studio

- **Created:** 2026-12-29 · **Last updated:** 2026-12-29
- **Baseline:** MB-Studio `v0.4.0` (`a96567e4f`, C++ Qt Widgets `qtui`, Plugin ABI v4)
- **Origin request:** `"参考workspace/agent-skills，将未集成的功能整理成一个task"`
- **Goal:** Track and systematically integrate the remaining unintegrated MB-System capabilities—classic interactive Motif GUIs, typed CLI processing recipes, MB-System GMT supplement templates, and specialized sonar data views—into the cross-platform MB-Studio workbench.
- **Scope / Non-goals:**
  - *In scope:* Workbench services (`src/mbstudio/kernel`, `plugins/mbsystem`, `plugins/project`), Qt Widgets UI (`plugins/qtui`), tri-lingual localization (`en`, `ja`, `zh_CN`), and unit/UI tests (`src/mbstudio/tests`).
  - *Already covered at baseline:* All 46 core `src/utilities` CLIs plus `mbgrd2gltf`, `mbmesh`, `mbotps`, `mbnavadjustmerge`, `dump_gsf`, and `gmt` are built and registered in the Programs page ([ToolService.cpp](../../src/mbstudio/plugins/mbsystem/ToolService.cpp)); 15 of them are wired into typed workflow forms ([ProcessingService.cpp](../../src/mbstudio/plugins/mbsystem/ProcessingService.cpp)); `mbedit`/`mbeditviz` and `mbgrdviz` core workflows are replaced by MB-Studio's Sounding Editor and 2D/3D Terrain Viewer.
  - *Non-goal for now:* Porting deprecated utilities (`src/deprecated`) or bundling POSIX-only Perl/Shell runtime dependencies on Windows.

## Progress summary

| Phase | Total | Done | In Progress | Todo | Blocked | Deferred | Cancelled |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Phase 1 — Typed Workflow & Calibration Extensions | 6 | 0 | 0 | 6 | 0 | 0 | 0 |
| Phase 2 — Classic Interactive MB-System Editors | 4 | 0 | 0 | 4 | 0 | 0 | 0 |
| Phase 3 — Cartography & Multi-Sensor Data Views | 5 | 0 | 0 | 5 | 0 | 0 | 0 |
| Phase 4 — Macros & Platform-Gated Subsystems | 3 | 0 | 0 | 1 | 0 | 2 | 0 |
| **Total** | **18** | **0** | **0** | **16** | **0** | **2** | **0** |

## Next up / Handoff notes
- **Current focus:** `P1-01` (Patch Test & Calibration Corrections) or `P1-02` (SVP Extraction & Automated Matching) for quick workflow wins, or `P2-01` (`mbnavedit` replacement) if prioritizing missing interactive editors.
- **Resume context:**
  - Baseline: `master` (tracking MB-Studio `v0.4.0` / `a96567e4f` onwards); branch off `master` per phase/item.
  - Every UI-facing task must route all new user-visible strings through `plugins/qtui/i18n/` (`en`, `ja`, `zh_CN`) and pass `src/mbstudio/plugins/qtui/i18n/check_translations.py`.
  - Every `IProcessingService` / `ProjectService` change must preserve job resource locking, project provenance/revisions, and Windows MinGW-w64 path handling (including spaces and UTF-8).
  - Write a focused design plan under `docs/plans/` before starting any multi-module Phase 2 or Phase 3 item.

---

## Phase 1 — Typed Workflow & Calibration Extensions

Extend `IProcessingService` and the workbench workflow panels to cover high-value MB-System CLI tools that currently exist only in the generic Programs runner.

- [ ] **P1-01** Patch test & calibration corrections (`mbrolltimelag`, `mbmakeplatform`, heading/time-lag biases) — `todo` · `P0`
  - **Scope:** Extend `CorrectionParameters` and the Corrections panel to support heading bias, attitude/navigation time lag, platform lever-arm files (`.plf` via `mbmakeplatform`), and roll time-lag estimation (`mbrolltimelag`). Add an overlap profile comparison helper for patch-test surveys (e.g., reciprocal/cross lines).
  - **Acceptance:** Typed parameters map explicitly to `mbset` / `mbmakeplatform` / `mbrolltimelag` options; project correction revisions mark affected lines *corrections pending*; unit tests cover command plan generation; `en`/`ja`/`zh_CN` translations pass `check_translations.py`.
- [ ] **P1-02** SVP extraction & automated profile matching (`mbsvplist`, `mbsvpselect`) — `todo` · `P0`
  - **Scope:** Extract embedded sound velocity profiles from survey lines (`mbsvplist`), maintain a project SVP list, and expose `mbsvpselect` strategies (nearest in time, nearest in space, interpolated) in the Corrections workflow.
  - **Acceptance:** Users can extract SVPs from imported swath lines, assign SVPs per line via `mbsvpselect`, and see generated `.svp` provenance recorded in project history; covered by `MbSystemPluginTest` / `ProjectServiceTest`.
- [ ] **P1-03** GPS-derived tide generation (`mbgpstide`) — `todo` · `P1`
  - **Scope:** Add a "GPS altitude tide (`mbgpstide`)" mode alongside static tide files and `mbotps` in `CorrectionParameters` and the Corrections form.
  - **Acceptance:** Generates per-line tide files via `mbgpstide`, configures `mbset` (`TIDEMODE`/`TIDEFILE`), and tracks outputs as project job artifacts with unit test coverage.
- [ ] **P1-04** 3D voxel cleaning & backscatter filtering (`mbvoxelclean`, `mbfilter`) — `todo` · `P1`
  - **Scope:** Add `mbvoxelclean` as an optional step in the Clean workflow for steep/complex terrain, and add `mbfilter` options (smoothing/median/contrast filtering for amplitude and sidescan) in the Mosaic / backscatter preparation workflow.
  - **Acceptance:** Both tools expose typed parameters with explicit CLI mapping, warnings, and resource declarations in `ProcessingService`; covered by command-plan unit tests and localized UI.
- [ ] **P1-05** Batch format conversion & swath diagnostics (`mbcopy`, `mbhistogram`, `mbgetesf`, `mbdumpesf`) — `todo` · `P2`
  - **Scope:** Add structured project actions for batch format conversion (`mbcopy`), interactive depth/amplitude/sidescan histogram charts (`mbhistogram`), and edit-save-file inspection/extraction (`mbdumpesf`, `mbgetesf`).
  - **Acceptance:** Users can run format conversion or inspect `.esf` / histograms on selected survey lines without manually composing CLI flags; outputs register cleanly in job history.
- [ ] **P1-06** 3D swath meshing & raw sidescan layout (`mbmesh`, `mbsslayout`) — `todo` · `P2`
  - **Scope:** Wire `mbmesh` (direct 3D surface meshing from swath bathymetry) and `mbsslayout` (laying out raw sidescan onto a topography model) into typed recipes and project products.
  - **Acceptance:** Command plans validate inputs/outputs, avoid job output collisions, and register resulting meshes/products in `ProjectService`.

---

## Phase 2 — Classic Interactive MB-System Editors

Replace the remaining X11/Motif interactive tools (`mbnavedit`, `mbvelocitytool`, `mbnavadjust`) that are unavailable on Windows and absent from the MB-Studio workbench.

- [ ] **P2-01** Interactive navigation editor (`mbnavedit` replacement) — `todo` · `P0`
  - **Scope:** Add a navigation editor document view showing synchronized time-series plots of longitude, latitude, speed, heading, and timestamps; support outlier flagging, interpolation/smoothing, undo/redo, `.nve` export, and `mbprocess` parameter registration (`NAVADJMODE` / `NAVFILE`).
  - **Acceptance:** Edits persist to MB-System-compatible `.nve` files without modifying raw swath files, trigger *edits/corrections pending* status on affected lines, and pass unit + Qt UI tests on all supported locales.
- [ ] **P2-02** Interactive SVP editor & refraction preview (`mbvelocitytool` replacement) — `todo` · `P0` · `depends: P1-02`
  - **Scope:** Add an interactive sound-velocity profile document combining a draggable depth-vs-velocity curve editor with live ray-traced across-track bathymetry profiles to diagnose and remove refraction residuals ("smile/frown" artifacts).
  - **Acceptance:** Editing SVP nodes updates across-track depth profiles interactively; saving writes an MB-System `.svp` file, updates `mbprocess` SVP parameters via `mbset`, and marks lines for reprocessing.
- [ ] **P2-03** Interactive navigation adjustment & crossover tie-point editor (`mbnavadjust` / `mbnavadjustfine` replacement) — `todo` · `P1` · `depends: P2-01`
  - **Scope:** Build a project-integrated navigation adjustment service and UI on top of the existing cross-platform `mbnavadjust_core` library (`src/mbnavadjust/CMakeLists.txt`) and `mbnavadjustmerge`: detect survey crossings, display paired crossover grids/contours, support manual and automatic (ICP) tie-point picking, run the network inversion solver, and apply adjusted navigation back to project lines.
  - **Acceptance:** End-to-end crossover detection, tie-point editing, inversion, and `.na*` / `mbprocess` application run cleanly without X11/Motif on Windows, Linux, and macOS; verified with fixture survey crossings in automated tests.
- [ ] **P2-04** Sounding editor & terrain viewer parity upgrades (`mbedit` / `mbgrdviz` remaining gaps) — `todo` · `P2`
  - **Scope:** Add stacked multi-ping waterfall mode and amplitude/sidescan-linked flagging to the Sounding Editor; add interactive site/route waypoint editing (with `mbroutetime` support) and multi-grid overlay/difference inspection to the 2D/3D Terrain Viewer.
  - **Acceptance:** New view tools persist cleanly in project view state, maintain sounding identity/ESF compatibility, and pass `QtUiTest`.

---

## Phase 3 — Cartography & Multi-Sensor Data Views

Broaden MB-Studio's cartographic templates and non-bathymetry sonar data workflows.

- [ ] **P3-01** MB-System GMT supplement figure templates (`gmt mbswath`, `gmt mbcontour`, `gmt mbgrdtiff`) — `todo` · `P1`
  - **Scope:** Extend `FigureParameters` and `ProcessingService::figure()` with templates that invoke MB-System's bundled GMT supplement modules (`mbswath` for swath bathymetry/amplitude/sidescan plots, `mbcontour` for swath contours, and `mbgrdtiff` for illuminated GeoTIFFs) inside isolated GMT sessions.
  - **Acceptance:** Each new figure template generates valid PNG/PDF/PS/GeoTIFF products, verifies GMT + Ghostscript dependencies upfront, and passes command-plan and integration tests.
- [ ] **P3-02** Per-ping sidescan & amplitude waterfall inspector — `todo` · `P1`
  - **Scope:** Extend `ISwathService` and the Line Inspector to read and display per-ping backscatter amplitude and sidescan waterfall strips synchronized with navigation and bathymetry.
  - **Acceptance:** Opening a swath line containing amplitude/sidescan (e.g., Kongsberg EM122 `.all` / `.mb59`) renders calibrated waterfall imagery with cursor readout and contrast controls.
- [ ] **P3-03** Water column visualization & inspection — `todo` · `P2`
  - **Scope:** Add a service and document view to read MBIO water-column records (e.g., Kongsberg `.all` `0x6B`, `.kmall` `#MWC`) and render per-ping acoustic fan wedges and along-track echogram curtains.
  - **Acceptance:** Files with water-column records display fan/curtain views with gain/threshold controls without regressing performance when water-column data is absent.
- [ ] **P3-04** Sub-bottom profiler & SEG-Y workflow (`mbextractsegy`, `mbsegyinfo`, `mbsegylist`, `mbsegygrid`, `mbsegypsd`, `mb7k2jstar`) — `todo` · `P2`
  - **Scope:** Integrate sub-bottom extraction (`mbextractsegy`, `mb7k2jstar`), trace header inspection (`mbsegyinfo`, `mbsegylist`), seismic section gridding (`mbsegygrid`), PSD analysis (`mbsegypsd`), and a 2D seismic section viewer into projects.
  - **Acceptance:** Extracted SEG-Y files and gridded sub-bottom sections appear as typed project assets and open in a dedicated viewer with trace/time-depth cursor readout.
- [ ] **P3-05** AUV / ROV & auxiliary sensor converters (`mbusbl2fnv`, `mbminirovnav`, `mbfnv2navlab`, `mbnavlab2fnv`, `mbctdlist`, `mbauvloglist`, `mbmapscale`, `mbtime`) — `todo` · `P2`
  - **Scope:** Expose guided import/conversion dialogs for external USBL, Navlab, MiniROV, and AUV log files as well as CTD inspection (`mbctdlist`), linking converted `.fnv` navigation files directly to project lines.
  - **Acceptance:** Converted navigation files can be attached to survey lines for preprocessing/processing without hand-editing paths; covered by command-plan tests.

---

## Phase 4 — Macros & Platform-Gated Subsystems

Address POSIX-only macro scripts and optional MB-System subsystems currently disabled on Windows (see [windows-port.md](../windows-port.md)).

- [ ] **P4-01** Native cross-platform replacements for essential `mbm_*` macros — `todo` · `P2`
  - **Scope:** Audit the 25 Perl/Shell scripts in `src/macros/` and implement native MB-Studio equivalents for workflows not already superseded by the workbench (in particular `mbm_xbt` for XBT-to-SVP conversion, `mbm_bpr` for bottom-pressure-recorder tides, `mbm_phins2fnv`, `mbm_rollerror`, and `mbm_histplot`).
  - **Acceptance:** Replacement workflows run natively without Perl or a POSIX shell on Windows, Linux, and macOS, with unit tests against synthetic fixtures.
- [ ] **P4-02** Underwater photomosaicing & photogrammetry integration (`src/photo`, OpenCV) — `deferred` · `P2`
  - **Rationale:** `src/photo` (`mbphotomosaic`, `mbphotogrammetry`, `mbimagecorrect`, `mbgetphotocorrection`, `mbtiff2png`, `mbimagelist`) is currently disabled by default on Windows (`buildOpenCV=OFF`) due to OpenCV dependency size and packaging overhead. Revisit once an OpenCV vcpkg overlay and optical-imagery project model are scoped.
- [ ] **P4-03** Terrain-relative navigation & real-time sonar streaming (`src/mbtrn*`) — `deferred` · `P2`
  - **Rationale:** `src/mbtrn`, `src/mbtrnav`, `src/mbtrnframe`, and `src/mbtrnutils` (`mbtrnpp`, `mbgrd2octree`, `mbgrdtilemaker`, etc.) depend on POSIX sockets/LCM and target live shipboard/AUV streaming rather than offline desktop survey processing. Revisit only if real-time acquisition or Windows socket porting becomes a project goal.
