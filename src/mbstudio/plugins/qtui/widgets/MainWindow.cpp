#include "MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMimeData>
#include <QPainter>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>

#include "CommandPalette.h"
#include "Controls.h"
#include "Dialogs.h"
#include "Dock.h"
#include "DocumentArea.h"
#include "Inspector.h"
#include "Sidebar.h"
#include "Theme.h"
#include "WindowChrome.h"
#include "viewmodels/AppController.h"
#include "viewmodels/ProcessingViewModel.h"
#include "viewmodels/ProjectViewModel.h"
#include "viewmodels/SoundingEditorModel.h"
#include "viewmodels/VariantListModel.h"
#include "viewmodels/WorkspaceModel.h"

namespace mbstudio::ui {

namespace {

// Opens the command palette; shows what the window is about.
class SearchPill : public QAbstractButton {
 public:
  explicit SearchPill(QWidget *parent) : QAbstractButton(parent) {
    setFixedHeight(26);
    setAttribute(Qt::WA_Hover, true);
    setFocusPolicy(Qt::TabFocus);
  }
  void setShortcutText(const QString &text) {
    keys_ = text;
    update();
  }
  QSize sizeHint() const override { return QSize(360, 26); }
  QSize minimumSizeHint() const override { return QSize(140, 26); }

 protected:
  void paintEvent(QPaintEvent *) override {
    const Colors &c = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(hasFocus() ? c.accent : c.border);
    p.setBrush(underMouse() ? c.hover : c.base);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::kRadius, Theme::kRadius);
    icons::paint(&p, QRectF(9, 6, 14, 14), QStringLiteral("search"), c.faint);
    p.setFont(Theme::font(12));
    const QFontMetrics fm(p.font());
    int right = width() - 10;
    if (width() > 260) {
      p.setPen(c.faint);
      p.drawText(QRect(0, 0, right, height()), Qt::AlignRight | Qt::AlignVCenter, keys_);
      right -= fm.horizontalAdvance(keys_) + 10;
    }
    p.setPen(c.muted);
    p.drawText(QRect(30, 0, right - 30, height()), Qt::AlignLeft | Qt::AlignVCenter,
               fm.elidedText(text(), Qt::ElideRight, right - 30));
  }

 private:
  QString keys_;
};

// Minimise, maximise or close, when MB-Studio draws the title bar.
class WindowButton : public QAbstractButton {
 public:
  WindowButton(const QString &icon, const QString &name, bool close, QWidget *parent)
      : QAbstractButton(parent), icon_(icon), close_(close) {
    setAccessibleName(name);
    setToolTip(name);
    setFixedSize(44, 40);
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover, true);
  }

 protected:
  void paintEvent(QPaintEvent *) override {
    const Colors &c = Theme::colors();
    QPainter p(this);
    const bool hot = underMouse() || isDown();
    if (hot)
      p.fillRect(rect(), close_ ? QColor(0xc4, 0x2b, 0x1c) : isDown() ? c.active : c.hover);
    icons::paint(&p, QRectF((width() - 15) / 2.0, (height() - 15) / 2.0, 15, 15), icon_,
                 hot && close_ ? QColor(Qt::white) : c.muted);
  }

 private:
  QString icon_;
  bool close_;
};

// Shown while files are dragged over the window.
class DropHint : public QWidget {
 public:
  explicit DropHint(QWidget *parent) : QWidget(parent) {
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    hide();
  }
  void showText(const QString &text) {
    text_ = text;
    setGeometry(parentWidget()->rect());
    raise();
    show();
  }

 protected:
  void paintEvent(QPaintEvent *) override {
    const Colors &c = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    QColor veil = c.base;
    veil.setAlpha(215);
    p.fillRect(rect(), veil);
    p.setPen(QPen(c.accent, 1.5, Qt::DashLine));
    p.setBrush(c.accentSoft);
    p.drawRoundedRect(QRectF(rect()).adjusted(16, 16, -16, -16), 10, 10);
    p.setPen(c.text);
    p.setFont(Theme::font(15, QFont::DemiBold));
    p.drawText(rect().adjusted(40, 0, -40, 0), Qt::AlignCenter | Qt::TextWordWrap, text_);
  }

 private:
  QString text_;
};

struct Preset {
  bool sidebar, inspector, dock;
  const char *panel;
  int left, right, bottom;
  const char *workspace;
};

const Preset *preset(const QString &name) {
  static const QHash<QString, Preset> presets = {
      {QStringLiteral("overview"), {true, true, false, "", 264, 300, 200, "map"}},
      {QStringLiteral("editing"), {true, true, false, "", 240, 290, 200, "editor"}},
      {QStringLiteral("modeling"), {true, true, false, "grid", 256, 320, 200, "map"}},
      {QStringLiteral("cartography"), {false, true, false, "figure", 256, 340, 200, "map"}},
      {QStringLiteral("delivery"), {true, true, true, "export", 256, 320, 200, "history"}}};
  const auto it = presets.constFind(name);
  return it == presets.constEnd() ? nullptr : &it.value();
}

}  // namespace

MainWindow::MainWindow(AppController *app) : QWidget(nullptr), app_(app), chrome_(new WindowChrome(this)) {
  setObjectName(QStringLiteral("mainWindow"));
  setMinimumSize(860, 540);
  setAcceptDrops(true);
  sidebarVisible_ = app->uiValue(QStringLiteral("leftVisible"), true).toBool();
  inspectorVisible_ = app->uiValue(QStringLiteral("rightVisible"), true).toBool();
  dockVisible_ = app->uiValue(QStringLiteral("dockVisible"), false).toBool();
  chrome_->setWindow(this);
  auto *layout = new QVBoxLayout(this);
  layout->setSpacing(0);
  applyFrame();
  build();

  connect(chrome_, &WindowChrome::windowStateChanged, this, &MainWindow::applyFrame);
  connect(app, &AppController::uiAction, this, &MainWindow::handleAction);
  connect(app, &AppController::notify, this, [this](const QString &message) { toast_->showMessage(message); });
  connect(app, &AppController::languageChanged, this, [this]() { QTimer::singleShot(0, this, &MainWindow::build); });
  connect(app, &AppController::darkThemeChanged, this, [this]() { Theme::instance().setDark(app_->darkTheme()); });
  connect(app->projectModel(), &ProjectViewModel::projectChanged, this, &MainWindow::refreshTitle);
  connect(app->projectModel(), &ProjectViewModel::projectChanged, this, &MainWindow::refreshActions);
  connect(app->projectModel(), &ProjectViewModel::selectionChanged, this, [this]() {
    // the inspector describes what was selected last
    if (app_->projectModel()->selectedCount() > 0)
      setSelectedProduct(QString());
    refreshActions();
  });
  connect(app->workspaceModel(), &WorkspaceModel::currentChanged, this, &MainWindow::refreshActions);
  connect(app->workspaceModel(), &WorkspaceModel::countChanged, this,
          [this]() { QTimer::singleShot(0, this, &MainWindow::ensureDocument); });
}

MainWindow::~MainWindow() = default;

void MainWindow::restore() { chrome_->restoreGeometry(QStringLiteral("main"), 1440, 900); }

void MainWindow::ensureDocument() {
  // closing the last tab leads back to where work starts
  if (app_->workspaceModel()->count() == 0)
    app_->openWorkspace(app_->projectModel()->isOpen() ? QStringLiteral("map") : QStringLiteral("start"));
}

// ---------------------------------------------------------------- building

void MainWindow::build() {
  if (root_ != nullptr) {
    layout()->removeWidget(root_);
    root_->hide();
    root_->deleteLater();
    palette_->hide();
    palette_->deleteLater();
    qDeleteAll(actions_);
    actions_.clear();
  }
  root_ = new QWidget(this);
  auto *column = new QVBoxLayout(root_);
  column->setContentsMargins(0, 0, 0, 0);
  column->setSpacing(0);

  buildMenu();
  header_ = buildHeader();
  column->addWidget(header_);
  column->addWidget(separator(Qt::Horizontal, root_));

  columns_ = new QSplitter(Qt::Horizontal, root_);
  columns_->setHandleWidth(1);
  columns_->setChildrenCollapsible(false);
  sidebar_ = new Sidebar(app_, columns_);
  rows_ = new QSplitter(Qt::Vertical, columns_);
  rows_->setHandleWidth(1);
  rows_->setChildrenCollapsible(false);
  documents_ = new DocumentArea(app_, rows_);
  documents_->setMinimumHeight(180);
  dock_ = new BottomDock(app_, rows_);
  inspector_ = new Inspector(app_, columns_);
  inspector_->setObjectName(QStringLiteral("inspector"));
  columns_->setStretchFactor(0, 0);
  columns_->setStretchFactor(1, 1);
  columns_->setStretchFactor(2, 0);
  rows_->setStretchFactor(0, 1);
  rows_->setStretchFactor(1, 0);
  const auto size = [this](const char *key, int fallback) {
    const int v = app_->uiValue(QString::fromLatin1(key), fallback).toInt();
    return v > 40 ? v : fallback;
  };
  const int left = size("leftWidth", 264), right = size("rightWidth", 300), bottom = size("bottomHeight", 200);
  columns_->setSizes({left, std::max(400, width() - left - right), right});
  rows_->setSizes({std::max(300, height() - bottom), bottom});
  connect(columns_, &QSplitter::splitterMoved, this, [this]() {
    const QList<int> sizes = columns_->sizes();
    if (sidebar_->isVisible())
      app_->setUiValue(QStringLiteral("leftWidth"), sizes[0]);
    if (inspector_->isVisible())
      app_->setUiValue(QStringLiteral("rightWidth"), sizes[2]);
  });
  connect(rows_, &QSplitter::splitterMoved, this,
          [this]() { app_->setUiValue(QStringLiteral("bottomHeight"), rows_->sizes()[1]); });
  column->addWidget(columns_, 1);
  column->addWidget(separator(Qt::Horizontal, root_));
  auto *status = new StatusBar(app_, root_);
  setRegion(status, "chrome");
  column->addWidget(status);
  layout()->addWidget(root_);

  connect(sidebar_, &Sidebar::productSelected, this, [this](const QString &id) {
    setSelectedProduct(id);
    if (!id.isEmpty()) {
      openPanel(QString());
      inspectorVisible_ = true;
      applyVisibility();
    }
  });
  connect(sidebar_, &Sidebar::lineSelected, this, [this]() { setSelectedProduct(QString()); });
  connect(sidebar_, &Sidebar::panelRequested, this,
          [this](const QString &kind) { openPanel(kind == panel_ && inspector_->isVisible() ? QString() : kind); });
  connect(inspector_, &Inspector::panelRequested, this, &MainWindow::openPanel);
  connect(inspector_, &Inspector::panelClosed, this, [this]() { openPanel(QString()); });
  connect(inspector_, &Inspector::contentChanged, this, &MainWindow::applyVisibility);
  connect(dock_, &BottomDock::closeRequested, this, [this]() {
    dockVisible_ = false;
    applyVisibility();
  });
  connect(dock_, &BottomDock::jobLogRequested, this, [this](qint64 id) { jobLogDialog(app_, id, this)->open(); });
  connect(status, &StatusBar::jobsRequested, this, [this]() { showDock(BottomDock::Jobs); });
  connect(status, &StatusBar::logRequested, this, [this]() { showDock(BottomDock::Log); });

  palette_ = new CommandPalette(app_, this);
  palette_->setUsable([this](const QString &command) {
    const QAction *a = action(command);
    return a == nullptr || a->isEnabled();
  });
  connect(palette_, &CommandPalette::productChosen, sidebar_, &Sidebar::productSelected);
  if (toast_ == nullptr)
    toast_ = new Toast(this);
  toast_->raise();
  if (dropHint_ == nullptr)
    dropHint_ = new DropHint(this);
  chrome_->setTitleBar(header_);

  // what was shown before the language changed
  sidebar_->setSelectedProduct(product_);
  sidebar_->setActivePanel(panel_);
  inspector_->setProduct(product_);
  inspector_->setPanel(panel_);
  refreshTitle();
  refreshActions();
  applyVisibility();
}

void MainWindow::buildMenu() {
  static const QHash<QString, const char *> titles = {
      {QStringLiteral("file"), QT_TR_NOOP("File")},         {QStringLiteral("edit"), QT_TR_NOOP("Edit")},
      {QStringLiteral("view"), QT_TR_NOOP("View")},         {QStringLiteral("data"), QT_TR_NOOP("Data")},
      {QStringLiteral("process"), QT_TR_NOOP("Process")},   {QStringLiteral("analysis"), QT_TR_NOOP("Analysis")},
      {QStringLiteral("window"), QT_TR_NOOP("Window")},     {QStringLiteral("help"), QT_TR_NOOP("Help")}};
  static const QStringList order = {QStringLiteral("file"),    QStringLiteral("edit"),     QStringLiteral("view"),
                                    QStringLiteral("data"),    QStringLiteral("process"),  QStringLiteral("analysis"),
                                    QStringLiteral("window"),  QStringLiteral("help")};
  menu_ = new Menu(root_);
  menu_->setObjectName(QStringLiteral("menuBar"));
  menu_->setAccessibleName(tr("Menu"));
  QHash<QString, Menu *> menus;
  for (const QString &id : order) {
    auto *sub = new Menu(tr(titles.value(id)), menu_);
    sub->setObjectName(QStringLiteral("menu_") + id);
    menus.insert(id, sub);
    menu_->addMenu(sub);
  }
  int order_ = 0;
  QHash<QString, int> last;
  for (const QVariant &v : app_->actions()) {
    const QVariantMap a = v.toMap();
    const QString command = a.value(QStringLiteral("command")).toString();
    Menu *menu = menus.value(a.value(QStringLiteral("menu")).toString(), menus.value(QStringLiteral("window")));
    // actions whose order numbers are in another ten belong to another group
    order_ = a.value(QStringLiteral("order")).toInt() / 10;
    if (last.contains(menu->objectName()) && last.value(menu->objectName()) != order_)
      menu->addSeparator();
    last.insert(menu->objectName(), order_);
    auto *action = new QAction(a.value(QStringLiteral("title")).toString(), this);
    QList<QKeySequence> keys;
    const QString shortcut = a.value(QStringLiteral("shortcut")).toString();
    if (!shortcut.isEmpty())
      keys << QKeySequence(shortcut);
    if (command == QLatin1String("ui:edit:redo"))
      keys << QKeySequence(QStringLiteral("Ctrl+Shift+Z"));
    action->setShortcuts(keys);
    connect(action, &QAction::triggered, this, [this, command]() { app_->trigger(command); });
    menu->addAction(action);
    addAction(action);
    if (actions_.contains(command))
      delete actions_.take(command);
    actions_.insert(command, action);
  }
  for (const char *toggle : {"ui:toggle:sidebar", "ui:toggle:inspector", "ui:toggle:dock"})
    if (QAction *a = action(QString::fromLatin1(toggle)))
      a->setCheckable(true);
  auto *open = new QAction(this);
  open->setShortcut(QKeySequence(Qt::Key_F10));
  connect(open, &QAction::triggered, this, &MainWindow::openMenu);
  addAction(open);
  actions_.insert(QStringLiteral("menu"), open);
  auto *log = new QAction(this);
  log->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
  connect(log, &QAction::triggered, this, [this]() { showDock(BottomDock::Log); });
  addAction(log);
  actions_.insert(QStringLiteral("log"), log);
}

QWidget *MainWindow::buildHeader() {
  auto *header = new QWidget(root_);
  header->setObjectName(QStringLiteral("titleBar"));
  setRegion(header, "chrome");
  header->setFixedHeight(40);
  auto *grid = new QGridLayout(header);
  grid->setContentsMargins(8, 0, chrome_->active() ? 0 : 8, 0);
  grid->setSpacing(0);
  const auto button = [this, header](const char *icon, const QString &tip, const char *name) {
    auto *b = new IconButton(QString::fromLatin1(icon), tip, header);
    b->setObjectName(QString::fromLatin1(name));
    return b;
  };
  const auto keyed = [this](const QString &text, const char *command) {
    const QAction *a = action(QString::fromLatin1(command));
    const QString keys = a != nullptr ? a->shortcut().toString(QKeySequence::NativeText) : QString();
    return keys.isEmpty() ? text : QStringLiteral("%1 (%2)").arg(text, keys);
  };

  auto *left = new QHBoxLayout;
  left->setSpacing(2);
  menuButton_ = button("menu", tr("Menu (F10)"), "menuButton");
  sidebarButton_ = button("panel-left", keyed(tr("Sidebar"), "ui:toggle:sidebar"), "sidebarButton");
  left->addWidget(menuButton_);
  left->addWidget(sidebarButton_);
  left->addStretch(1);
  grid->addLayout(left, 0, 0);

  auto *pill = new SearchPill(header);
  pill->setObjectName(QStringLiteral("windowTitle"));
  if (const QAction *a = action(QStringLiteral("ui:palette")))
    pill->setShortcutText(a->shortcut().toString(QKeySequence::NativeText));
  pill->setToolTip(tr("Search actions, survey lines, products and programs"));
  pill->setText(tr("Search or run…"));
  connect(pill, &QAbstractButton::clicked, this, [this]() { palette_->open(); });
  grid->addWidget(pill, 0, 1);

  auto *right = new QHBoxLayout;
  right->setSpacing(2);
  right->addStretch(1);
  dockButton_ = button("panel-bottom", keyed(tr("Jobs and log"), "ui:toggle:dock"), "dockButton");
  inspectorButton_ = button("panel-right", keyed(tr("Properties"), "ui:toggle:inspector"), "inspectorButton");
  settingsButton_ = button("settings-2", tr("Theme and language"), "settingsButton");
  right->addWidget(dockButton_);
  right->addWidget(inspectorButton_);
  right->addWidget(settingsButton_);
  for (IconButton *b : {sidebarButton_, dockButton_, inspectorButton_})
    b->setCheckable(true);
  if (chrome_->active()) {
    right->addSpacing(6);
    auto *minimize = new WindowButton(QStringLiteral("minus"), tr("Minimise"), false, header);
    minimize->setObjectName(QStringLiteral("minimizeButton"));
    auto *maximize = new WindowButton(QStringLiteral("square"), tr("Maximise"), false, header);
    maximize->setObjectName(QStringLiteral("maximizeButton"));
    auto *close = new WindowButton(QStringLiteral("x"), tr("Close"), true, header);
    close->setObjectName(QStringLiteral("closeButton"));
    connect(minimize, &QAbstractButton::clicked, chrome_, &WindowChrome::minimize);
    connect(maximize, &QAbstractButton::clicked, chrome_, &WindowChrome::toggleMaximize);
    connect(close, &QAbstractButton::clicked, chrome_, &WindowChrome::close);
    for (QWidget *w : {minimize, maximize, close})
      right->addWidget(w);
  }
  grid->addLayout(right, 0, 2);
  grid->setColumnStretch(0, 1);
  grid->setColumnStretch(2, 1);

  connect(menuButton_, &QAbstractButton::clicked, this, &MainWindow::openMenu);
  connect(sidebarButton_, &QAbstractButton::clicked, this, [this]() { handleAction(QStringLiteral("toggle:sidebar")); });
  connect(dockButton_, &QAbstractButton::clicked, this, [this]() { handleAction(QStringLiteral("toggle:dock")); });
  connect(inspectorButton_, &QAbstractButton::clicked, this, [this]() { handleAction(QStringLiteral("toggle:inspector")); });
  connect(settingsButton_, &QAbstractButton::clicked, this, &MainWindow::settingsMenu);
  return header;
}

void MainWindow::openMenu() { menu_->popup(menuButton_->mapToGlobal(QPoint(0, menuButton_->height() + 4))); }

void MainWindow::settingsMenu() {
  auto *menu = new Menu(this);
  menu->setObjectName(QStringLiteral("settingsMenu"));
  menu->setAttribute(Qt::WA_DeleteOnClose, true);
  menu->addChoice(tr("Dark"), app_->darkTheme(), [this]() { app_->setDarkTheme(true); });
  menu->addChoice(tr("Light"), !app_->darkTheme(), [this]() { app_->setDarkTheme(false); });
  menu->addSeparator();
  menu->addChoice(tr("Language of the system"), app_->language().isEmpty(), [this]() { app_->setLanguage(QString()); });
  for (const QVariant &v : app_->languages()) {
    const QVariantMap l = v.toMap();
    const QString code = l.value(QStringLiteral("code")).toString();
    menu->addChoice(l.value(QStringLiteral("name")).toString(), app_->language() == code,
                    [this, code]() { app_->setLanguage(code); });
  }
  const QPoint corner = settingsButton_->mapToGlobal(QPoint(settingsButton_->width(), settingsButton_->height() + 4));
  menu->popup(corner - QPoint(menu->sizeHint().width(), 0));
}

// ------------------------------------------------------------------- state

void MainWindow::refreshTitle() {
  const ProjectViewModel *project = app_->projectModel();
  setWindowTitle(project->isOpen() ? project->name() + QStringLiteral(" — MB-Studio") : QStringLiteral("MB-Studio"));
}

void MainWindow::refreshActions() {
  const ProjectViewModel *project = app_->projectModel();
  const bool open = project->isOpen(), selected = project->selectedCount() > 0;
  const bool editor = app_->workspaceModel()->currentWorkspace() == QLatin1String("editor");
  // a disabled action also leaves its shortcut (Del, Ctrl+A) to others
  for (auto it = actions_.begin(); it != actions_.end(); ++it) {
    const QString &command = it.key();
    if (command.startsWith(QLatin1String("ui:edit:")))
      it.value()->setEnabled(editor);
    else if (command.startsWith(QLatin1String("ui:panel:")) || command == QLatin1String("ui:closeProject") ||
             command == QLatin1String("ui:selectAllLines") || command == QLatin1String("ui:editor"))
      it.value()->setEnabled(open);
    else if (command == QLatin1String("ui:inspectSelected") || command == QLatin1String("ui:removeSelectedLines"))
      it.value()->setEnabled(selected);
  }
  if (QAction *a = action(QStringLiteral("ui:unsplit")))
    a->setEnabled(app_->workspaceModel()->split());
}

void MainWindow::applyVisibility() {
  if (inspector_ == nullptr)
    return;
  const bool content = inspector_->hasContent();
  sidebar_->setVisible(sidebarVisible_);
  inspector_->setVisible(inspectorVisible_ && content);
  dock_->setVisible(dockVisible_);
  sidebarButton_->setChecked(sidebarVisible_);
  inspectorButton_->setChecked(inspectorVisible_ && content);
  inspectorButton_->setEnabled(content);
  dockButton_->setChecked(dockVisible_);
  const auto check = [this](const char *command, bool on) {
    if (QAction *a = action(QString::fromLatin1(command)))
      a->setChecked(on);
  };
  check("ui:toggle:sidebar", sidebarVisible_);
  check("ui:toggle:inspector", inspectorVisible_);
  check("ui:toggle:dock", dockVisible_);
  app_->setUiValue(QStringLiteral("leftVisible"), sidebarVisible_);
  app_->setUiValue(QStringLiteral("rightVisible"), inspectorVisible_);
  app_->setUiValue(QStringLiteral("dockVisible"), dockVisible_);
}

void MainWindow::applyFrame() {
  // the window system needs an edge of the window to resize it with; with
  // native hit testing (Windows) the content reaches the edge
  const bool edge = chrome_->active() && !chrome_->maximized();
  const int margin = !edge ? 0 : chrome_->nativeFrame() ? 1 : 4;
  layout()->setContentsMargins(margin, margin, margin, margin);
  update();
}

void MainWindow::showDock(int tab) {
  dock_->showTab(tab);
  dockVisible_ = true;
  applyVisibility();
}

void MainWindow::setSelectedProduct(const QString &assetId) {
  if (product_ == assetId)
    return;
  product_ = assetId;
  sidebar_->setSelectedProduct(assetId);
  inspector_->setProduct(assetId);
}

void MainWindow::openPanel(const QString &kind) {
  if (kind == QLatin1String("import")) {
    handleAction(QStringLiteral("addData"));
    return;
  }
  if (!kind.isEmpty() && kind != QLatin1String("regenerate")) {
    if (!app_->projectModel()->isOpen()) {
      toast_->showMessage(tr("Open or create a project first"));
      return;
    }
    app_->processingModel()->setKind(kind);
    inspectorVisible_ = true;
  }
  panel_ = kind == QLatin1String("regenerate") ? QString() : kind;
  sidebar_->setActivePanel(panel_);
  inspector_->setPanel(panel_);
  applyVisibility();
}

void MainWindow::applyPreset(const QString &name) {
  const Preset *p = preset(name == QLatin1String("reset") ? QStringLiteral("overview") : name);
  if (p == nullptr)
    return;
  sidebarVisible_ = p->sidebar;
  inspectorVisible_ = p->inspector;
  dockVisible_ = p->dock;
  openPanel(app_->projectModel()->isOpen() ? QString::fromLatin1(p->panel) : QString());
  columns_->setSizes({p->left, std::max(300, columns_->width() - p->left - p->right), p->right});
  rows_->setSizes({std::max(200, rows_->height() - p->bottom), p->bottom});
  app_->setUiValue(QStringLiteral("leftWidth"), p->left);
  app_->setUiValue(QStringLiteral("rightWidth"), p->right);
  app_->setUiValue(QStringLiteral("bottomHeight"), p->bottom);
  if (name == QLatin1String("reset"))
    return;
  const QString workspace = QString::fromLatin1(p->workspace);
  if (workspace == QLatin1String("editor")) {
    const int open = app_->workspaceModel()->indexOf(workspace);
    if (open >= 0)
      app_->workspaceModel()->setCurrentIndex(open);
    else
      handleAction(QStringLiteral("editor"));
  } else {
    app_->openWorkspace(workspace);
  }
}

// ----------------------------------------------------------------- actions

QString MainWindow::currentGridPath() const {
  const WorkspaceModel *workspaces = app_->workspaceModel();
  ProjectViewModel *project = app_->projectModel();
  const QString workspace = workspaces->currentWorkspace();
  if (workspace == QLatin1String("grid") || workspace == QLatin1String("terrain"))
    return workspaces->currentArgument();
  if (!product_.isEmpty() && project->productInfo(product_).value(QStringLiteral("mappable")).toBool())
    return project->productPath(product_);
  // the newest grid of the project
  const auto products = qobject_cast<VariantListModel *>(project->products())->items();
  for (auto it = products.rbegin(); it != products.rend(); ++it)
    if (it->value(QStringLiteral("type")).toString() == QLatin1String("grid") && it->value(QStringLiteral("exists")).toBool())
      return it->value(QStringLiteral("path")).toString();
  return QString();
}

void MainWindow::editAction(const QString &name) {
  auto *editor = qobject_cast<SoundingEditorModel *>(app_->workspaceModel()->currentDocument());
  if (editor == nullptr) {
    toast_->showMessage(tr("Open the sounding editor to edit soundings"));
    return;
  }
  if (name == QLatin1String("undo"))
    editor->undo();
  else if (name == QLatin1String("redo"))
    editor->redo();
  else if (name == QLatin1String("flag"))
    editor->flagSelected();
  else if (name == QLatin1String("unflag"))
    editor->unflagSelected();
  else if (name == QLatin1String("selectAll"))
    editor->selectAll();
  else if (name == QLatin1String("clearSelection"))
    editor->clearSelection();
  else if (name == QLatin1String("save"))
    editor->save();
}

void MainWindow::handleAction(const QString &name) {
  ProjectViewModel *project = app_->projectModel();
  WorkspaceModel *workspaces = app_->workspaceModel();
  const auto rest = [&name](const char *prefix) { return name.mid(static_cast<int>(qstrlen(prefix))); };
  if (name == QLatin1String("newProject")) {
    newProjectDialog(app_, this)->open();
  } else if (name == QLatin1String("openProject")) {
    openProjectDialog();
  } else if (name == QLatin1String("addData") || name == QLatin1String("addFolder")) {
    if (project->isOpen())
      addDataDialog(name == QLatin1String("addFolder"));
    else
      newProjectDialog(app_, this)->open();
  } else if (name == QLatin1String("openFile")) {
    openFileDialog();
  } else if (name == QLatin1String("closeProject")) {
    project->closeProject();
  } else if (name == QLatin1String("quit")) {
    close();
  } else if (name == QLatin1String("toggleTheme")) {
    app_->setDarkTheme(!app_->darkTheme());
  } else if (name == QLatin1String("toggle:sidebar")) {
    sidebarVisible_ = !sidebarVisible_;
    applyVisibility();
  } else if (name == QLatin1String("toggle:inspector")) {
    inspectorVisible_ = !inspectorVisible_;
    applyVisibility();
  } else if (name == QLatin1String("toggle:dock")) {
    dockVisible_ = !dockVisible_;
    applyVisibility();
  } else if (name == QLatin1String("palette")) {
    palette_->open();
  } else if (name == QLatin1String("help")) {
    app_->openDocumentation();
  } else if (name == QLatin1String("website")) {
    app_->openWebSite();
  } else if (name == QLatin1String("about")) {
    aboutDialog(app_, this)->open();
  } else if (name == QLatin1String("editor")) {
    app_->openEditor();
  } else if (name == QLatin1String("terrain") || name == QLatin1String("gridView")) {
    const QString grid = currentGridPath();
    if (grid.isEmpty())
      toast_->showMessage(tr("Make or open a grid first"));
    else if (name == QLatin1String("gridView"))
      app_->openGrid(grid);
    else  // beside the grid it is made from
      app_->openTerrain(grid, workspaces->currentWorkspace() == QLatin1String("grid") ? 1 : -1);
  } else if (name == QLatin1String("splitRight")) {
    const int i = workspaces->currentIndex();
    if (i >= 0)
      workspaces->moveToGroup(i, workspaces->group(i) == 0 ? 1 : 0);
  } else if (name == QLatin1String("unsplit")) {
    workspaces->unsplit();
  } else if (name == QLatin1String("closeTab")) {
    workspaces->close(workspaces->currentIndex());
  } else if (name == QLatin1String("inspectSelected")) {
    if (project->selectedCount() > 0)
      app_->inspectLine(project->selectedIds().value(0));
    else
      toast_->showMessage(tr("Select a survey line first"));
  } else if (name == QLatin1String("selectAllLines")) {
    project->selectAll();
  } else if (name == QLatin1String("removeSelectedLines")) {
    project->removeSelectedLines();
  } else if (name.startsWith(QLatin1String("edit:"))) {
    editAction(rest("edit:"));
  } else if (name.startsWith(QLatin1String("preset:"))) {
    applyPreset(rest("preset:"));
  } else if (name.startsWith(QLatin1String("workspace:"))) {
    app_->openWorkspace(rest("workspace:"));
  } else if (name.startsWith(QLatin1String("panel:"))) {
    openPanel(rest("panel:"));
  }
}

void MainWindow::openFileDialog() {
  const QString path = QFileDialog::getOpenFileName(
      this, tr("Open a project, swath file or grid"), QString(),
      QStringList({tr("Projects, swath data and grids (*.mbsproj *.mb* *.all *.kmall *.s7k *.gsf *.xtf *.jsf *.grd *.nc)"),
                   tr("GMT grids (*.grd *.nc)"), tr("All files (*)")})
          .join(QStringLiteral(";;")));
  if (!path.isEmpty())
    app_->openFile(path);
}

void MainWindow::openProjectDialog() {
  const QString path = QFileDialog::getOpenFileName(this, tr("Open project"), QString(), tr("MB-Studio projects (*.mbsproj)"));
  if (!path.isEmpty() && app_->projectModel()->openProject(path))
    app_->openWorkspace(QStringLiteral("map"));
}

void MainWindow::addDataDialog(bool folder) {
  QStringList paths;
  if (folder)
    paths << QFileDialog::getExistingDirectory(this, tr("Add a folder of survey files"));
  else
    paths = QFileDialog::getOpenFileNames(
        this, tr("Add survey files"), QString(),
        QStringList({tr("Swath data (*.all *.kmall *.s7k *.gsf *.xtf *.jsf *.mb* *.fbt *.wcd *.xse *.hsx *.sdf *.raw)"),
                     tr("All files (*)")})
            .join(QStringLiteral(";;")));
  paths.removeAll(QString());
  if (paths.isEmpty())
    return;
  QVariantList data;
  for (const QString &p : paths)
    data << p;
  app_->projectModel()->addData(data);
}

// ------------------------------------------------------------------ events

void MainWindow::closeEvent(QCloseEvent *event) {
  if (app_->unsavedEdits() && !closeConfirmed_) {
    event->ignore();
    if (findChild<Dialog *>(QStringLiteral("unsavedDialog")) == nullptr)
      unsavedDialog([this]() {
        closeConfirmed_ = true;
        close();
      }, this)->open();
    return;
  }
  chrome_->saveGeometry(QStringLiteral("main"));
  event->accept();
}

void MainWindow::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  p.fillRect(rect(), c.chrome);
  if (chrome_->active() && !chrome_->maximized()) {
    p.setPen(c.borderStrong);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
  }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
  if (!event->mimeData()->hasUrls())
    return;
  event->acceptProposedAction();
  static_cast<DropHint *>(dropHint_)->showText(app_->projectModel()->isOpen()
                                                   ? tr("Drop swath files or folders to add them to the project")
                                                   : tr("Drop a project, swath files or grids to open them"));
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent *) { dropHint_->hide(); }

void MainWindow::dropEvent(QDropEvent *event) {
  dropHint_->hide();
  QVariantList data;
  for (const QUrl &url : event->mimeData()->urls()) {
    const QString path = AppController::toLocalFile(url);
    if (app_->projectModel()->isOpen() && !AppController::isGridFile(path) && !AppController::isProjectFile(path))
      data << path;
    else
      app_->openUrl(url);
  }
  if (!data.isEmpty())
    app_->projectModel()->addData(data);
  event->acceptProposedAction();
}

}  // namespace mbstudio::ui
