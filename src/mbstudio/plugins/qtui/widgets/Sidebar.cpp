#include "Sidebar.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QPainter>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include "Controls.h"
#include "ListView.h"
#include "Theme.h"
#include "viewmodels/AppController.h"
#include "viewmodels/ProcessingViewModel.h"
#include "viewmodels/ProjectViewModel.h"
#include "viewmodels/VariantListModel.h"
#include "viewmodels/WorkspaceModel.h"

namespace mbstudio::ui {

namespace {

enum { kKind = Qt::UserRole, kIcon };
enum ProductAction { kShowOnMap, kMakeAgain };

VariantListModel *listModel(QObject *model) { return qobject_cast<VariantListModel *>(model); }

}  // namespace

// The name of the project; opens the project menu.
class ProjectButton : public QAbstractButton {
 public:
  explicit ProjectButton(QWidget *parent) : QAbstractButton(parent) {
    setFixedHeight(32);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover, true);
  }

 protected:
  void paintEvent(QPaintEvent *) override {
    const Colors &c = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (underMouse() || isDown() || hasFocus()) {
      p.setPen(Qt::NoPen);
      p.setBrush(isDown() ? c.active : c.hover);
      p.drawRoundedRect(rect(), Theme::kRadius - 1, Theme::kRadius - 1);
    }
    p.setFont(Theme::font(13, QFont::DemiBold));
    p.setPen(c.text);
    const QFontMetrics fm(p.font());
    const QString shown = fm.elidedText(text(), Qt::ElideMiddle, width() - 36);
    p.drawText(rect().adjusted(8, 0, -28, 0), Qt::AlignLeft | Qt::AlignVCenter, shown);
    icons::paint(&p, QRectF(12 + fm.horizontalAdvance(shown), (height() - 14) / 2.0, 14, 14), QStringLiteral("chevron-down"),
                 c.faint);
  }
};

Sidebar::Sidebar(AppController *app, QWidget *parent) : QWidget(parent), app_(app), project_(app->projectModel()) {
  setRegion(this, "chrome");
  setMinimumWidth(200);
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 6, 0, 6);
  layout->setSpacing(0);

  switcher_ = new ProjectButton(this);
  switcher_->setObjectName(QStringLiteral("projectButton"));
  auto *top = new QHBoxLayout;
  top->setContentsMargins(6, 0, 6, 4);
  top->addWidget(switcher_);
  layout->addLayout(top);
  connect(switcher_, &QAbstractButton::clicked, this, &Sidebar::projectMenu);

  // views
  navModel_ = new QStandardItemModel(this);
  nav_ = new ListView(this);
  nav_->setObjectName(QStringLiteral("navigation"));
  nav_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  nav_->setRowFunction([this](const QModelIndex &i) {
    Row row;
    row.icon = i.data(kIcon).toString();
    row.title = i.data(Qt::DisplayRole).toString();
    row.selected = app_->workspaceModel()->currentWorkspace() == i.data(kKind).toString();
    return row;
  });
  nav_->setModel(navModel_);
  layout->addWidget(nav_);
  connect(nav_, &ListView::picked, this, [this](const QModelIndex &i) { app_->openWorkspace(i.data(kKind).toString()); });
  connect(app_->workspaceModel(), &WorkspaceModel::currentChanged, nav_->viewport(), qOverload<>(&QWidget::update));

  const auto section = [this, layout](const QString &title, ListView *list, const char *key, int stretch) {
    auto *s = new Section(title, this);
    s->setInset(14);  // like the icons of the rows
    auto *box = new QWidget(this);
    auto *row = new QVBoxLayout(box);
    row->setContentsMargins(0, 8, 0, 0);
    row->addWidget(s);
    s->addWidget(list, 1);
    layout->addWidget(box, stretch);
    const QString setting = QString::fromLatin1(key);
    s->setExpanded(app_->uiValue(setting, true).toBool());
    connect(s, &Section::toggled, this, [this, setting](bool expanded) {
      app_->setUiValue(setting, expanded);
      refreshLists();
    });
    return s;
  };

  // processing chain
  stepModel_ = new QStandardItemModel(this);
  const QList<QPair<QString, QString>> steps = {
      {QStringLiteral("preprocess"), tr("Preprocess")}, {QStringLiteral("clean"), tr("Clean")},
      {QStringLiteral("edit"), tr("Edit soundings")},
      {QStringLiteral("corrections"), tr("Corrections")}, {QStringLiteral("process"), tr("Process")},
      {QStringLiteral("grid"), tr("Grid")},             {QStringLiteral("mosaic"), tr("Mosaic")},
      {QStringLiteral("figure"), tr("Figure")},         {QStringLiteral("export"), tr("Export")}};
  for (const auto &s : steps) {
    auto *item = new QStandardItem(s.second);
    item->setData(s.first, kKind);
    stepModel_->appendRow(item);
  }
  steps_ = new ListView(this);
  steps_->setObjectName(QStringLiteral("workflow"));
  steps_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  steps_->setRowFunction([this](const QModelIndex &i) {
    const Colors &c = Theme::colors();
    const QString kind = i.data(kKind).toString();
    const QVariantMap p = project_->progress();
    const auto count = [&p](const char *key) { return p.value(QString::fromLatin1(key)).toInt(); };
    bool done = false;
    int n = 0;
    QString tip;
    if (kind == QLatin1String("preprocess")) {
      n = count("preprocessed");
      tip = tr("Make files MB-System can process; recommended for raw vendor formats");
    } else if (kind == QLatin1String("clean")) {
      done = p.value(QStringLiteral("cleaned")).toBool();
      tip = tr("Flag outliers automatically");
    } else if (kind == QLatin1String("edit")) {
      done = p.value(QStringLiteral("edited")).toBool();
      tip = tr("Flag soundings by hand in 3D and ping by ping");
    } else if (kind == QLatin1String("corrections")) {
      done = p.value(QStringLiteral("corrected")).toBool();
      tip = tr("Sound velocity, biases, draft, tide");
    } else if (kind == QLatin1String("process")) {
      n = count("processed");
      tip = tr("Apply edits and corrections");
    } else if (kind == QLatin1String("grid")) {
      n = count("grids");
      tip = tr("Terrain model with quality grids");
    } else if (kind == QLatin1String("mosaic")) {
      n = count("mosaics");
      tip = tr("Amplitude or sidescan");
    } else if (kind == QLatin1String("figure")) {
      for (const QVariantMap &a : listModel(project_->products())->items())
        n += a.value(QStringLiteral("type")).toString() == QLatin1String("figure") ? 1 : 0;
      tip = tr("Map figure (GMT)");
    } else {
      n = count("exports");
      tip = tr("GeoTIFF, LAS, XYZ, glTF");
    }
    done = done || n > 0;
    const QVariantMap next = project_->nextAction();
    Row row;
    row.title = i.data(Qt::DisplayRole).toString();
    row.icon = done ? QStringLiteral("circle-check") : QStringLiteral("circle-dashed");
    row.iconColor = done ? c.success : c.faint;
    row.selected = activePanel_ == kind;
    row.tip = tip;
    const bool perLine = kind == QLatin1String("preprocess") || kind == QLatin1String("process");
    if (n > 0)
      row.trailing = perLine ? QStringLiteral("%1/%2").arg(n).arg(count("lines")) : QString::number(n);
    if (next.value(QStringLiteral("kind")).toString() == kind) {
      row.icon = QStringLiteral("circle-dot");
      row.iconColor = c.accent;
      row.badge = tr("Next");
      row.badgeColor = c.accent;
      row.tip = next.value(QStringLiteral("reason")).toString();
    }
    return row;
  });
  steps_->setModel(stepModel_);
  steps_->setFixedHeight(steps_->contentHeight());
  stepSection_ = section(tr("Workflow"), steps_, "section/workflow", 0);
  connect(steps_, &ListView::picked, this, [this](const QModelIndex &i) {
    const QString kind = i.data(kKind).toString();
    if (kind == QLatin1String("edit"))
      app_->trigger(QStringLiteral("ui:editor"));
    else
      emit panelRequested(kind);
  });

  // survey lines
  lines_ = new ListView(this);
  lines_->setObjectName(QStringLiteral("lineList"));
  lines_->setKeyboardPicks(true);
  lines_->setPlaceholder(tr("Add survey files or a folder. The formats are detected; statistics and navigation are read "
                            "in the background."));
  lines_->setRowFunction([this](const QModelIndex &i) {
    const Colors &c = Theme::colors();
    const QVariantMap l = listModel(project_->lines())->get(i.row());
    const QString status = l.value(QStringLiteral("status")).toString();
    const bool missing = l.value(QStringLiteral("missing")).toBool();
    const bool inspected = l.value(QStringLiteral("inspected")).toBool();
    Row row;
    row.icon = Theme::lineStateIcon(status, missing);
    row.iconColor = Theme::lineState(status, missing);
    row.title = l.value(QStringLiteral("name")).toString();
    row.selected = l.value(QStringLiteral("selected")).toBool();
    const QString state = missing                                           ? tr("file not found")
                          : status == QLatin1String("processed")            ? tr("processed")
                          : status == QLatin1String("edits-pending")        ? tr("edits pending")
                          : status == QLatin1String("corrections-pending")  ? tr("corrections pending")
                          : status == QLatin1String("processing-required")  ? tr("processing required")
                                                                            : tr("unprocessed");
    if (missing) {
      row.titleColor = c.danger;
      row.trailing = state;
    } else if (!inspected) {
      row.trailing = tr("reading…");
    } else {
      row.trailing = formatNumber(l.value(QStringLiteral("trackKm")), 1) + QStringLiteral(" km");
    }
    row.tip = row.title + QLatin1Char('\n') + state + QStringLiteral(" · ") +
              l.value(QStringLiteral("formatName")).toString() +
              (inspected ? QStringLiteral(" · ") + tr("%1 pings").arg(l.value(QStringLiteral("records")).toLongLong())
                         : QString());
    return row;
  });
  lines_->setModel(listModel(project_->lines()));
  lineSection_ = section(tr("Survey lines"), lines_, "section/lines", 3);
  auto *add = new IconButton(QStringLiteral("plus"), tr("Add survey data"), this);
  add->setObjectName(QStringLiteral("addLines"));
  add->setExtent(24, 15);
  lineSection_->addHeaderWidget(add);
  lineSection_->addHeaderSpacing(6);
  connect(add, &QAbstractButton::clicked, this, [this, add]() {
    auto *menu = new Menu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose, true);
    menu->add(tr("Add files…"), [this]() { app_->trigger(QStringLiteral("ui:addData")); });
    menu->add(tr("Add a folder…"), [this]() { app_->trigger(QStringLiteral("ui:addFolder")); });
    menu->popup(add->mapToGlobal(QPoint(0, add->height() + 2)));
  });
  connect(lines_, &ListView::picked, this, [this](const QModelIndex &i, Qt::KeyboardModifiers modifiers) {
    const QString id = listModel(project_->lines())->get(i.row()).value(QStringLiteral("lineId")).toString();
    project_->select(id, (modifiers & Qt::ControlModifier) ? 1 : (modifiers & Qt::ShiftModifier) ? 2 : 0);
    emit lineSelected();
  });
  connect(lines_, &ListView::opened, this, [this](const QModelIndex &i) {
    app_->inspectLine(listModel(project_->lines())->get(i.row()).value(QStringLiteral("lineId")).toString());
  });
  connect(lines_, &ListView::menuRequested, this, [this](const QModelIndex &i, const QPoint &pos) {
    lineMenu(listModel(project_->lines())->get(i.row()).value(QStringLiteral("lineId")).toString(), pos);
  });
  connect(lines_, &ListView::selectAllRequested, project_, &ProjectViewModel::selectAll);
  connect(lines_, &ListView::clearRequested, project_, &ProjectViewModel::clearSelection);

  // products
  products_ = new ListView(this);
  products_->setObjectName(QStringLiteral("productList"));
  products_->setKeyboardPicks(true);
  products_->setPlaceholder(tr("Grids, mosaics, figures and exports appear here."));
  products_->setRowFunction([this](const QModelIndex &i) {
    const Colors &c = Theme::colors();
    const QVariantMap a = listModel(project_->products())->get(i.row());
    const QString type = a.value(QStringLiteral("type")).toString();
    const QString status = a.value(QStringLiteral("status")).toString();
    const bool quality = a.value(QStringLiteral("quality")).toBool();
    const bool mappable = a.value(QStringLiteral("mappable")).toBool();
    const bool shown = a.value(QStringLiteral("layer")).toBool() && a.value(QStringLiteral("visible")).toBool();
    Row row;
    // the quality grids of a grid follow it, indented
    row.title = !quality                               ? a.value(QStringLiteral("label")).toString()
                : type.contains(QLatin1String("_sd")) ? tr("Standard deviation")
                                                       : tr("Data count");
    row.indent = quality ? 24 : 0;
    if (!quality)
      row.icon = type == QLatin1String("grid")     ? QStringLiteral("mountain")
                 : type == QLatin1String("mosaic") ? QStringLiteral("grid-3x3")
                 : type == QLatin1String("figure") ? QStringLiteral("image")
                                                   : QStringLiteral("file-output");
    row.selected = a.value(QStringLiteral("assetId")).toString() == selectedProduct_;
    row.tip = row.title + QLatin1Char('\n') + a.value(QStringLiteral("path")).toString();
    if (!a.value(QStringLiteral("exists")).toBool()) {
      row.dim = true;
      row.tip += QLatin1Char('\n') + tr("file not found");
    }
    const int stale = a.value(QStringLiteral("staleInputs")).toInt();
    if (!quality && status == QLatin1String("outdated")) {
      row.badge = tr("outdated");
      row.badgeColor = Theme::productState(status);
      row.tip += QLatin1Char('\n') + tr("Made from data of %1 survey line(s) that changed since; make it again").arg(stale);
      if (a.value(QStringLiteral("regenerable")).toBool())
        row.actions.push_back({kMakeAgain, QStringLiteral("refresh-cw"), tr("Make again with the current data"), false, QColor()});
    } else if (!quality && status == QLatin1String("pending")) {
      row.badge = tr("pending");
      row.badgeColor = Theme::productState(status);
      row.tip += QLatin1Char('\n') + tr("%1 of its survey lines have edits or corrections to process").arg(stale);
    }
    if (mappable)
      row.actions.push_back({kShowOnMap, shown ? QStringLiteral("eye") : QStringLiteral("eye-off"),
                             shown ? tr("Hide on the map") : tr("Show on the map"), shown, c.muted});
    return row;
  });
  products_->setModel(listModel(project_->products()));
  productSection_ = section(tr("Products"), products_, "section/products", 2);
  const auto asset = [this](const QModelIndex &i) { return listModel(project_->products())->get(i.row()); };
  connect(products_, &ListView::picked, this, [this, asset](const QModelIndex &i) {
    emit productSelected(asset(i).value(QStringLiteral("assetId")).toString());
  });
  connect(products_, &ListView::opened, this, [this, asset](const QModelIndex &i) {
    const QVariantMap a = asset(i);
    if (a.value(QStringLiteral("mappable")).toBool())
      app_->openGrid(project_->productPath(a.value(QStringLiteral("assetId")).toString()));
    else if (a.value(QStringLiteral("type")).toString() == QLatin1String("figure"))
      app_->openFigure(a.value(QStringLiteral("assetId")).toString());
    else
      app_->showInFolder(a.value(QStringLiteral("path")).toString());
  });
  connect(products_, &ListView::menuRequested, this, [this, asset](const QModelIndex &i, const QPoint &pos) {
    const QString id = asset(i).value(QStringLiteral("assetId")).toString();
    emit productSelected(id);
    productMenu(id, pos);
  });
  connect(products_, &ListView::actionTriggered, this, [this, asset](const QModelIndex &i, int action) {
    const QVariantMap a = asset(i);
    const QString id = a.value(QStringLiteral("assetId")).toString();
    if (action == kMakeAgain)
      project_->regenerateProduct(id);
    else
      project_->setLayerVisible(id, !(a.value(QStringLiteral("layer")).toBool() && a.value(QStringLiteral("visible")).toBool()));
  });
  connect(products_, &ListView::clearRequested, this, [this]() { emit productSelected(QString()); });
  layout->addStretch(0);

  connect(project_, &ProjectViewModel::projectChanged, this, &Sidebar::refresh);
  for (QObject *model : {project_->lines(), project_->products()}) {
    connect(listModel(model), &QAbstractItemModel::modelReset, this, &Sidebar::refreshLists);
    connect(listModel(model), &VariantListModel::countChanged, this, &Sidebar::refreshLists);
  }
  connect(project_, &ProjectViewModel::selectionChanged, this, &Sidebar::refreshLists);
  connect(project_, &ProjectViewModel::progressChanged, steps_->viewport(), qOverload<>(&QWidget::update));
  refresh();
}

void Sidebar::refresh() {
  const bool open = project_->isOpen();
  switcher_->setText(open ? project_->name() : tr("No project"));
  switcher_->setToolTip(open ? project_->root() : QString());
  navModel_->clear();
  const auto view = [this](const QString &id, const QString &icon, const QString &title) {
    auto *item = new QStandardItem(title);
    item->setData(id, kKind);
    item->setData(icon, kIcon);
    navModel_->appendRow(item);
  };
  if (open) {
    view(QStringLiteral("map"), QStringLiteral("map"), tr("Map"));
    view(QStringLiteral("history"), QStringLiteral("history"), tr("History"));
  } else {
    view(QStringLiteral("start"), QStringLiteral("house"), tr("Start"));
  }
  view(QStringLiteral("programs"), QStringLiteral("square-terminal"), tr("Programs"));
  nav_->setFixedHeight(nav_->contentHeight());
  for (Section *s : {stepSection_, lineSection_, productSection_})
    s->parentWidget()->setVisible(open);
  refreshLists();
}

void Sidebar::refreshLists() {
  const int selected = project_->selectedCount();
  const int lines = project_->lineCount();
  lineSection_->setCount(lines == 0 ? QString()
                         : selected > 0 ? tr("%1 of %2").arg(selected).arg(lines) : QString::number(lines));
  const int products = listModel(project_->products())->count();
  productSection_->setCount(products == 0 ? QString() : QString::number(products));
  // a list is as high as its rows, and the two share the room when it is short
  const QList<QPair<Section *, ListView *>> lists = {{lineSection_, lines_}, {productSection_, products_}};
  for (const auto &l : lists) {
    const int content = l.second->model()->rowCount() == 0 ? 72 : l.second->contentHeight();
    l.second->setMinimumHeight(std::min(content, 84));
    l.first->parentWidget()->setMaximumHeight(l.first->expanded() ? content + 28 + 8 + 2 : 28 + 8);
    l.second->viewport()->update();
  }
}

void Sidebar::setSelectedProduct(const QString &assetId) {
  selectedProduct_ = assetId;
  products_->viewport()->update();
}

void Sidebar::setActivePanel(const QString &kind) {
  activePanel_ = kind;
  steps_->viewport()->update();
}

void Sidebar::projectMenu() {
  auto *menu = new Menu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose, true);
  menu->setMinimumWidth(switcher_->width());
  const QStringList recent = project_->recentProjects().mid(0, 8);
  for (const QString &path : recent) {
    const bool current = project_->isOpen() && QFileInfo(path) == QFileInfo(project_->file());
    QAction *a = menu->addChoice(QFileInfo(path).completeBaseName(), current,
                                 [this, path, current]() { current ? app_->openWorkspace(QStringLiteral("map")) : void(app_->openFile(path)); });
    a->setToolTip(path);
  }
  if (!recent.isEmpty())
    menu->addSeparator();
  const bool available = project_->available();
  menu->add(tr("New project…"), [this]() { app_->trigger(QStringLiteral("ui:newProject")); }, available);
  menu->add(tr("Open project…"), [this]() { app_->trigger(QStringLiteral("ui:openProject")); }, available);
  if (project_->isOpen()) {
    menu->addSeparator();
    menu->add(tr("Show in folder"), [this]() { app_->showInFolder(project_->file()); });
    menu->add(tr("Close project"), [this]() { app_->trigger(QStringLiteral("ui:closeProject")); });
  }
  menu->popup(switcher_->mapToGlobal(QPoint(0, switcher_->height() + 2)));
}

void Sidebar::lineMenu(const QString &lineId, const QPoint &pos) {
  if (!project_->isSelected(lineId))
    project_->select(lineId, 0);
  emit lineSelected();
  const QVariantMap line = project_->lineInfo(lineId);
  const QString path = line.value(QStringLiteral("path")).toString();
  const int versions = line.value(QStringLiteral("versions")).toInt();
  auto *menu = new Menu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose, true);
  menu->add(tr("Inspect"), [this, lineId]() { app_->inspectLine(lineId); });
  if (versions >= 2)
    menu->add(tr("Inspect the original file"), [this, lineId]() { app_->inspectLine(lineId, QStringLiteral("original")); });
  menu->add(tr("Edit the soundings"), [this]() { app_->openEditor(); });
  menu->addSeparator();
  menu->add(tr("Process the selected lines…"), [this]() { emit panelRequested(QStringLiteral("process")); });
  menu->add(tr("Grid the selected lines…"), [this]() { emit panelRequested(QStringLiteral("grid")); });
  menu->add(tr("Statistics with mbinfo"), [this, path]() { app_->runToolOn(QStringLiteral("mbinfo"), path); });
  menu->addSeparator();
  menu->add(tr("Show in folder"), [this, path]() { app_->showInFolder(path); });
  menu->add(tr("Remove from the project"), [this]() { project_->removeSelectedLines(); });
  menu->popup(pos);
}

void Sidebar::productMenu(const QString &assetId, const QPoint &pos) {
  const QVariantMap a = project_->productInfo(assetId);
  const QString path = project_->productPath(assetId);
  const bool mappable = a.value(QStringLiteral("mappable")).toBool();
  auto *menu = new Menu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose, true);
  if (mappable) {
    menu->add(tr("Open"), [this, path]() { app_->openGrid(path); });
    menu->add(tr("Open in 3D"), [this, path]() { app_->openTerrain(path); });
  } else if (a.value(QStringLiteral("type")).toString() == QLatin1String("figure")) {
    menu->add(tr("Open"), [this, assetId]() { app_->openFigure(assetId); });
  }
  if (a.value(QStringLiteral("regenerable")).toBool())
    menu->add(tr("Make again with the current data"), [this, assetId]() { project_->regenerateProduct(assetId); });
  if (mappable) {
    menu->addSeparator();
    const auto step = [this, assetId](const QString &kind) {
      app_->processingModel()->setKind(kind);
      app_->processingModel()->setValue(QStringLiteral("source"), assetId);
      emit panelRequested(kind);
    };
    menu->add(tr("Map figure (GMT)…"), [step]() { step(QStringLiteral("figure")); });
    menu->add(tr("Export…"), [step]() { step(QStringLiteral("export")); });
  }
  menu->addSeparator();
  menu->add(tr("Show in folder"), [this, path]() { app_->showInFolder(path); });
  menu->add(tr("Remove from the project"), [this, assetId]() { project_->removeProduct(assetId, false); });
  menu->add(tr("Delete the files"), [this, assetId]() { project_->removeProduct(assetId, true); });
  menu->popup(pos);
}

}  // namespace mbstudio::ui
