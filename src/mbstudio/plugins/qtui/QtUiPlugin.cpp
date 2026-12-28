// MB-Studio user interface plugin: provides the graphical front end
// (IFrontend), made of Qt Widgets in C++.
//
// The user interface is a plugin like any other: it depends on the services
// of the "mbsystem" plugin only through their interfaces, and the kernel and
// the MB-System adapter run without it (mbstudio --headless / --command).
// Its own workspaces and menu actions are contributions in the kernel
// registry, exactly like those of other plugins.
#include <memory>

#include "QtFrontend.h"
#include "mbstudio/kernel/Kernel.h"
#include "mbstudio/kernel/Plugin.h"

namespace mbstudio::ui {

class QtUiPlugin : public IPlugin {
 public:
  PluginInfo info() const override {
    PluginInfo info;
    info.id = "qtui";
    info.name = "Qt user interface";
    info.version = MBSTUDIO_VERSION;
    info.description = "Desktop user interface (Qt 6 Widgets)";
    info.dependencies = {"mbsystem"};
    return info;
  }
  bool initialize(Kernel &kernel, std::string &error) override {
    kernel.services().provide<IFrontend>(std::make_shared<QtFrontend>(), "qtui");
    return registerContributions(kernel, error);
  }
};

}  // namespace mbstudio::ui

MBSTUDIO_DECLARE_PLUGIN(mbstudio::ui::QtUiPlugin)
