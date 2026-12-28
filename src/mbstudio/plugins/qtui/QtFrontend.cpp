#include "QtFrontend.h"

#include <QApplication>
#include <QFileInfo>
#include <QIcon>

#include "mbstudio/kernel/Kernel.h"
#include "viewmodels/AppController.h"
#include "viewmodels/WorkspaceModel.h"
#include "widgets/MainWindow.h"
#include "widgets/Theme.h"

namespace mbstudio::ui {

namespace {

const char *kOwner = "qtui";

// The view of these workspaces (see widgets/Pages.h) has the name of the
// workspace.
WorkspaceContribution workspace(const char *id, const char *title, const char *icon, const char *category, int order,
                                bool singleton = true) {
  WorkspaceContribution w;
  w.id = id;
  w.title = title;
  w.icon = icon;
  w.category = category;
  w.view = id;
  w.owner = kOwner;
  w.order = order;
  w.singleton = singleton;
  return w;
}

ActionContribution action(const char *id, const char *title, const char *menu, const char *command,
                          const char *shortcut, const char *icon, int order) {
  return ActionContribution{id, title, menu, command, shortcut, icon, kOwner, order};
}

}  // namespace

bool registerContributions(Kernel &kernel, std::string &error) {
  const std::vector<WorkspaceContribution> workspaces = {
      workspace("start", "Start", "home", "view", 0),
      workspace("map", "Map", "map", "view", 10),
      // documents: one tab per grid, line, editor and figure
      workspace("grid", "Grid", "terrain", "view", 20, false),
      workspace("terrain", "3D terrain", "cube", "analysis", 25, false),
      workspace("inspect", "Line inspector", "waves", "view", 30, false),
      workspace("editor", "Sounding editor", "edit", "edit", 35, false),
      workspace("figure", "Figure", "image", "analysis", 38, false),
      workspace("history", "History", "history", "view", 40),
      workspace("programs", "Programs", "code", "tools", 60),
      workspace("formats", "Formats", "list", "tools", 70),
      workspace("plugins", "Plugins", "extension", "tools", 80),
  };
  // the menus put a separator between actions of different tens
  const std::vector<ActionContribution> actions = {
      action("app.openFile", "Open file…", "file", "ui:openFile", "Ctrl+O", "file", 12),
      action("app.closeProject", "Close project", "file", "ui:closeProject", "", "close", 40),
      action("app.quit", "Quit", "file", "ui:quit", "Ctrl+Q", "close", 99),
      action("edit.undo", "Undo", "edit", "ui:edit:undo", "Ctrl+Z", "undo", 10),
      action("edit.redo", "Redo", "edit", "ui:edit:redo", "Ctrl+Y", "redo", 11),
      action("edit.flag", "Flag the selected soundings", "edit", "ui:edit:flag", "Del", "flag", 20),
      action("edit.unflag", "Unflag the selected soundings", "edit", "ui:edit:unflag", "Ctrl+U", "flag-off", 21),
      action("edit.selectAll", "Select all soundings", "edit", "ui:edit:selectAll", "Ctrl+A", "check", 30),
      action("edit.clearSelection", "Clear the selection", "edit", "ui:edit:clearSelection", "", "close", 31),
      action("edit.save", "Save the edits", "edit", "ui:edit:save", "Ctrl+S", "save", 40),
      action("edit.editor", "Sounding editor", "data", "ui:editor", "Ctrl+Shift+E", "edit", 21),
      action("view.map", "Map", "view", "ui:workspace:map", "Ctrl+1", "map", 10),
      action("view.history", "History", "view", "ui:workspace:history", "Ctrl+2", "history", 11),
      action("view.programs", "Programs", "view", "ui:workspace:programs", "Ctrl+3", "code", 12),
      action("view.formats", "Formats", "view", "ui:workspace:formats", "", "list", 13),
      action("view.start", "Start", "view", "ui:workspace:start", "", "home", 14),
      action("view.sidebar", "Sidebar", "view", "ui:toggle:sidebar", "Ctrl+B", "panel-left", 20),
      action("view.inspector", "Properties", "view", "ui:toggle:inspector", "Ctrl+Alt+B", "panel-right", 21),
      action("view.dock", "Jobs and log", "view", "ui:toggle:dock", "Ctrl+J", "panel-bottom", 22),
      action("view.theme", "Light or dark theme", "view", "ui:toggleTheme", "", "moon", 80),
      action("analysis.terrain", "3D terrain view", "analysis", "ui:terrain", "Ctrl+T", "cube", 10),
      action("analysis.grid", "Open the grid", "analysis", "ui:gridView", "", "terrain", 11),
      action("window.splitRight", "Split: move the document to the right", "window", "ui:splitRight", "Ctrl+\\", "split", 10),
      action("window.unsplit", "Join the split view", "window", "ui:unsplit", "", "close", 11),
      action("window.closeTab", "Close the document", "window", "ui:closeTab", "Ctrl+W", "close", 12),
      action("window.overview", "Workspace: Overview", "window", "ui:preset:overview", "", "dashboard", 20),
      action("window.editing", "Workspace: Bathymetry editing", "window", "ui:preset:editing", "", "edit", 21),
      action("window.modeling", "Workspace: Modelling", "window", "ui:preset:modeling", "", "terrain", 22),
      action("window.cartography", "Workspace: Cartography", "window", "ui:preset:cartography", "", "map", 23),
      action("window.delivery", "Workspace: Delivery", "window", "ui:preset:delivery", "", "download", 24),
      action("window.resetLayout", "Reset the panel layout", "window", "ui:preset:reset", "", "rotate-ccw", 25),
      action("help.palette", "Command palette…", "help", "ui:palette", "Ctrl+Shift+P", "search", 1),
      action("help.programs", "Program help", "help", "ui:help", "F1", "help", 10),
      action("help.website", "MB-System web site", "help", "ui:website", "", "openInNew", 11),
      action("help.plugins", "Plugins", "help", "ui:workspace:plugins", "", "extension", 20),
      action("help.about", "About MB-Studio", "help", "ui:about", "", "info", 21),
  };
  return kernel.contributions().addAll(workspaces, actions, {}, &error);
}

int QtFrontend::run(Kernel &kernel, int argc, char **argv) {
  // High DPI rounding suited to fractional Windows scale factors (125%, 150%).
  QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
  QApplication app(argc, argv);
  QApplication::setApplicationName(QStringLiteral("MB-Studio"));
  QApplication::setOrganizationName(QStringLiteral("MB-Studio"));
  QApplication::setApplicationVersion(QString::fromStdString(kernel.config().version));
  QApplication::setWindowIcon(QIcon(QStringLiteral(":/mbstudio/images/mbstudio.png")));

  AppController controller(&kernel);
  Theme::instance().setDark(controller.darkTheme());
  Theme::install(app);
  MainWindow window(&controller);
  kernel.log(LogLevel::Info, "qtui", std::string("user interface started (Qt ") + qVersion() + ")");

  // Files given on the command line (or by "Open with" in Explorer).
  const QStringList args = QApplication::arguments();
  for (int i = 1; i < args.size(); i++)
    if (!args[i].startsWith(QLatin1Char('-')) && QFileInfo::exists(args[i]))
      controller.openFile(args[i]);
  if (controller.workspaceModel()->count() == 0)
    controller.openWorkspace(QStringLiteral("start"));

  window.restore();
  return QApplication::exec();
}

}  // namespace mbstudio::ui
