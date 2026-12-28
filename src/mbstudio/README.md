# MB-Studio architecture

MB-Studio is a **microkernel** application. The kernel knows nothing about
MB-System, Qt or any user interface; everything else, including the
graphical user interface, is a plugin.

```
                      ┌──────────────────────────────────────────┐
  mbstudio.exe  ───▶  │ kernel (mbstudio_kernel)                 │
  (host: starts the   │  PluginManager  ServiceRegistry          │
   kernel, hands      │  EventBus       CommandRegistry          │
   control to the     │  platform layer: paths, DLLs, processes  │
   front end or runs  └───────▲──────────────────▲───────────────┘
   --command ...)             │ services,        │ IFrontend,
                              │ commands, events │ uses services
              ┌───────────────┴───────┐   ┌──────┴────────────────────┐
              │ plugin: mbsystem      │   │ plugin: qtui              │
              │  formats, swath,      │   │  view models (C++)        │
              │  grids, rendering,    │   │  Qt Widgets (C++ only)    │
              │  MB-System programs   │   │                           │
              │  (MBIO, netCDF, CLI)  │   │                           │
              └───────────────────────┘   └───────────────────────────┘
```

## Kernel (`kernel/`)

- **Plugins** are shared libraries named `mbstudio-plugin-<name>` that export
  `mbstudio_plugin_abi_version`, `mbstudio_create_plugin` and
  `mbstudio_destroy_plugin` (`MBSTUDIO_DECLARE_PLUGIN`). The plugin manager
  loads them from `MBSTUDIO_PLUGIN_PATH` and `<prefix>/lib/mbstudio/plugins`,
  rejects other ABI versions, starts them in dependency order and stops them
  in reverse order. Plugins can be disabled with `--disable` or
  `MBSTUDIO_DISABLE_PLUGINS`.
- **Services** are interfaces declared in `include/mbstudio/api`, looked up by
  a string id (`T::kServiceId`), which works reliably across DLL boundaries.
- **Commands** expose plugin functionality by name with simple key/value
  arguments and results, for scripts, tests and alternative front ends.
- **Contributions** (`kernel/Contributions.h`) declare what a plugin adds to
  the workbench: workspaces (document views, named by the front end's views),
  menu actions bound to commands, and dock panels. The front end builds its
  menus, command palette and tabs from them, so a plugin adds a view without
  any change to the user interface: it provides an `IWidgetView`
  (`api/WidgetView.h`) as the service `mbstudio.view.<view>`.
- **Events** (`log.*`, `job.*`, `plugin.*`) are published synchronously; the
  user interface marshals them to its own thread.
- **Platform layer** (`include/mbstudio/platform`): UTF-8 paths (UTF-16 at
  the Win32 boundary), `LoadLibraryExW`/`dlopen`, a process runner
  (`CreateProcessW`/`fork`) with correct Windows argument quoting, live
  output, environment overrides and cancellation, and the transverse
  Mercator projections (UTM, local TM) of MB-System's projected grids
  (`Geodesy.h`).

## Plugins (`plugins/`)

- **mbsystem** adapts MB-System: data formats (`mb_format_description`),
  swath file inspection (`mb_read`), GMT grids (netCDF), colour shaded relief
  rendering, and the catalogue of MB-System programs, which it runs through the
  platform process runner. Commands: `formats.list`, `formats.identify`,
  `swath.inspect`, `grid.info`, `tools.list`, `tools.run`.
  It also provides the **job service** (`IJobService`: a queue of jobs made
  of program runs with structured argument lists and in-process steps, run on
  worker threads with cancel, retry, a log per job and `job.*` events; jobs
  declare the resources they read and write and conflicting jobs are
  serialised in submission order), the **processing service**
  (`IProcessingService`: typed recipes that map user parameters explicitly to
  the options of `mbpreprocess`, `mbclean`, `mbareaclean`, `mbset`,
  `mbprocess`, `mbgrid`, `mbmosaic`, the export programs and GMT figures in
  private GMT sessions) and the **sounding service** (`ISoundingService`: the
  soundings of a swath file with the edits of its edit save file applied,
  and saving edit events for `mbprocess`). Commands also include
  `grid.stats`, `processing.grid`, `jobs.list`, `jobs.cancel`,
  `soundings.info`, `figure.check`.
- **project** (Qt Core for JSON only) provides `IProjectService`: the project
  file, survey lines with their metadata, products, layers, the open views
  and the processing history with provenance. It writes the datalists,
  turns processing requests on a selection of lines into jobs and registers
  their products. Jobs declare the lines and files they use, outputs are
  reserved while jobs are queued, retries are new attempts, and lines and
  products carry revisions so that the project knows what needs processing
  and which products are outdated. Commands: `project.create`,
  `project.open`, `project.add`, `project.grid`, `project.figure`,
  `project.retry`, `project.info`.
- **qtui** provides the `IFrontend` service: a Qt Widgets user interface
  written in C++ only (no QML, no `.ui` files). It is layered:
  - `viewmodels/` – adapters between the kernel services and the interface.
    They hold all state and know no widgets: `AppController`,
    `ProjectViewModel`, `ProcessingViewModel` with the declarative parameter
    schemas of the processing forms, `JobListModel`, `WorkspaceModel` with
    one document object per tab and the split view, the document models
    `GridViewModel`, `TerrainViewModel`, `SwathViewModel` and
    `SoundingEditorModel` with the software renderer `SceneRenderer`,
    `ToolsViewModel`, `FormatListModel`, `LogModel`. Long running work runs on
    worker threads.
  - `widgets/` – presentation:
    - `Theme` has the colour, type and size tokens of the dark and the light
      theme, the style sheet made from them and the icons; `Controls` and
      `ListView` are the controls everything else is made of. New views use
      these rather than plain Qt widgets or colours of their own.
    - `MainWindow` puts together the header, `Sidebar` (views, workflow,
      survey lines, products), `DocumentArea` (tabs and split view),
      `Inspector` (properties and processing forms), `Dock` (jobs, log and
      status bar), `CommandPalette` and `Dialogs`.
    - `CanvasPages` (map, grid, 3D terrain, sounding editor, figure) and
      `InfoPages` (start, line inspector, history, programs, formats,
      plugins) are the document views; `MapView`, `TerrainView`,
      `EditorViews` and `TrackPlot` draw the data. `WindowChrome` is the
      optional title bar drawn by MB-Studio with native hit testing on
      Windows.
  - `icons/` – the [Lucide](https://lucide.dev) icons that are used (ISC
    license, `icons/LICENSE`), recoloured by the theme. To add one, copy its
    SVG file, list it in `qtui.qrc` and use it by its name.
  - `i18n/` – the Japanese and Chinese catalogues of the texts in `tr()`.

## Command line

```
mbstudio                              start the user interface
mbstudio --list-plugins               plugins and their state
mbstudio --list-services --list-commands
mbstudio --command swath.inspect path=line.mb88
mbstudio --command tools.run tool=mbinfo args="-I datalist.mb-1"
mbstudio --command project.create dir=D:\Surveys\EM122 name=EM122
mbstudio --command project.add project=D:\Surveys\EM122 path=D:\Data\EM122
mbstudio --command project.grid project=D:\Surveys\EM122 spacing=25
mbstudio --command project.figure project=D:\Surveys\EM122 name=map formats=png|pdf
mbstudio --command project.retry project=D:\Surveys\EM122 sequence=3
```

## Writing a plugin

```cpp
#include "mbstudio/kernel/Kernel.h"
#include "mbstudio/kernel/Plugin.h"

class HelloPlugin : public mbstudio::IPlugin {
 public:
  mbstudio::PluginInfo info() const override { return {"hello", "Hello", "1.0", "Example", {"mbsystem"}}; }
  bool initialize(mbstudio::Kernel &kernel, std::string &) override {
    kernel.commands().add({"hello.say", "Say hello", "", "hello"}, [](const mbstudio::ValueMap &args) {
      return mbstudio::CommandResult::success({{"text", "Hello " + mbstudio::getString(args, "name")}});
    });
    return true;
  }
};
MBSTUDIO_DECLARE_PLUGIN(HelloPlugin)
```

Build it with `mbstudio_add_plugin(<target> hello hello.cpp)` (see
`CMakeLists.txt`).

## Tests (`tests/`)

- `mbstudio_kernel_test` – kernel and platform layer (fixture plugin
  libraries, ABI and dependency handling, quoting, Unicode, processes).
- `mbstudio_mbsystem_test` – the MB-System services against real data and
  programs (including an `mbgrid` run).
- `mbstudio_project_test` – projects in folders with spaces and Chinese
  characters: import, metadata, gridding through the job service,
  persistence and the project commands; output reservation and serialised
  jobs, retries as new attempts, the editing loop (edit save file,
  `mbprocess`, outdated products, regeneration) and GMT figures in parallel
  sessions.
- `mbstudio_host_test` – the `mbstudio` executable in its command line modes.
- `mbstudio_qtui_test` – view models with fake and real services (documents
  and split view, the software renderer, the 3D terrain view, the sounding
  editor saving through the project, the window chrome hit test), and an
  offscreen test that uses the complete window with the mouse and the
  keyboard, fails on any Qt warning and saves screenshots of every workspace
  and panel.
