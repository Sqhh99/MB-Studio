// MB-Studio API - document views contributed by other plugins.
//
// A plugin that adds a workspace (WorkspaceContribution) names its view, and
// provides an IWidgetView as a service with the id "mbstudio.view." + view:
//
//   kernel.services().provideRaw(viewServiceId("magnetics"), view, "magnetics");
//
// The Qt Widgets front end asks it for a widget each time a document of the
// workspace is opened. Plugins without a user interface need none of this.
#pragma once

#include <string>

class QWidget;

namespace mbstudio {

class IWidgetView {
 public:
  virtual ~IWidgetView() = default;
  // argument: what the document shows, e.g. a file path. The front end owns
  // the widget. Called on the GUI thread.
  virtual QWidget *createWidget(const std::string &argument, QWidget *parent) = 0;
};

inline std::string viewServiceId(const std::string &view) { return "mbstudio.view." + view; }

}  // namespace mbstudio
