// MB-Studio user interface - the IFrontend service implementation.
#pragma once

#include <string>

#include "mbstudio/api/Frontend.h"

namespace mbstudio::ui {

class QtFrontend : public IFrontend {
 public:
  std::string name() const override { return "Qt Widgets"; }
  int run(Kernel &kernel, int argc, char **argv) override;
};

// Register the workspaces and menu actions of the user interface in the
// kernel's contribution registry (also used by the tests).
bool registerContributions(Kernel &kernel, std::string &error);

}  // namespace mbstudio::ui
