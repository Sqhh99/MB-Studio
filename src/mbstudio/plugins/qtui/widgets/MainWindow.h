// MB-Studio user interface - the main window.
//
//   header      the menu, the command search, buttons for the side panels and
//               the settings; also the title bar when MB-Studio draws it
//   sidebar     the project: views, processing steps, survey lines, products
//   documents   open documents in tabs, in one group or two side by side
//   inspector   the settings of a processing step, or the properties of the
//               active document and the selection
//   dock        jobs and log (hidden until asked for)
//   status bar  what runs, what is selected
//
// Everything shown comes from the view models of the AppController; the menus
// are made from the actions plugins contribute to the kernel. All parts are
// made again when the language changes.
#pragma once

#include <QHash>
#include <QPointer>
#include <QWidget>

class QAction;
class QSplitter;

namespace mbstudio::ui {

class AppController;
class BottomDock;
class CommandPalette;
class DocumentArea;
class IconButton;
class Inspector;
class Menu;
class Sidebar;
class Toast;
class WindowChrome;

class MainWindow : public QWidget {
  Q_OBJECT
 public:
  explicit MainWindow(AppController *app);
  ~MainWindow() override;
  // Show the window where it was the last time.
  void restore();
  // A front end action: the part of a command after "ui:".
  void handleAction(const QString &name);
  void openPanel(const QString &kind);
  void setSelectedProduct(const QString &assetId);
  QString panel() const { return panel_; }
  QAction *action(const QString &command) const { return actions_.value(command); }
  Menu *applicationMenu() const { return menu_; }
  Toast *toast() const { return toast_; }

 protected:
  void closeEvent(QCloseEvent *event) override;
  void paintEvent(QPaintEvent *event) override;
  void dragEnterEvent(QDragEnterEvent *event) override;
  void dragLeaveEvent(QDragLeaveEvent *event) override;
  void dropEvent(QDropEvent *event) override;

 private:
  void build();
  QWidget *buildHeader();
  void buildMenu();
  void refreshTitle();
  void refreshActions();
  void applyVisibility();
  void applyFrame();
  void showDock(int tab);
  void openMenu();
  void settingsMenu();
  void applyPreset(const QString &name);
  void editAction(const QString &name);
  QString currentGridPath() const;
  void ensureDocument();
  void openFileDialog();
  void openProjectDialog();
  void addDataDialog(bool folder);

  AppController *app_;
  WindowChrome *chrome_;
  QPointer<QWidget> root_;
  QWidget *header_ = nullptr;
  Menu *menu_ = nullptr;
  Sidebar *sidebar_ = nullptr;
  DocumentArea *documents_ = nullptr;
  Inspector *inspector_ = nullptr;
  BottomDock *dock_ = nullptr;
  QSplitter *columns_ = nullptr;
  QSplitter *rows_ = nullptr;
  CommandPalette *palette_ = nullptr;
  Toast *toast_ = nullptr;
  QWidget *dropHint_ = nullptr;
  IconButton *menuButton_ = nullptr, *settingsButton_ = nullptr;
  IconButton *sidebarButton_ = nullptr, *dockButton_ = nullptr, *inspectorButton_ = nullptr;
  IconButton *maximizeButton_ = nullptr;
  QHash<QString, QAction *> actions_;  // by command

  QString panel_, product_;
  bool sidebarVisible_, inspectorVisible_, dockVisible_;
  bool closeConfirmed_ = false;
};

}  // namespace mbstudio::ui
