#include <QEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QSplitter>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

#include "CanvasPages.h"
#include "EditorViews.h"
#include "MapView.h"
#include "Pages.h"
#include "TerrainView.h"
#include "Theme.h"
#include "viewmodels/AppController.h"
#include "viewmodels/GridViewModel.h"
#include "viewmodels/ProjectViewModel.h"
#include "viewmodels/SoundingEditorModel.h"
#include "viewmodels/TerrainViewModel.h"

namespace mbstudio::ui {

namespace {

constexpr int kMargin = 12;

double number(const QVariantMap &map, const char *key) { return map.value(QString::fromLatin1(key)).toDouble(); }

}  // namespace

// ---------------------------------------------------------------------------
// CanvasPage

CanvasPage::CanvasPage(QWidget *parent) : QWidget(parent) {
  bar_ = new FloatingBar(this);
  readout_ = new Readout(this);
  note_ = new Readout(this);
  note_->setFont(Theme::font(12));
  scale_ = new ColorScale(this);
  scale_->resize(180, 34);
  empty_ = new EmptyState(this);
  spinner_ = new Spinner(18, this);
  spinner_->hide();
  for (QWidget *w : {static_cast<QWidget *>(bar_), static_cast<QWidget *>(readout_), static_cast<QWidget *>(note_)})
    w->installEventFilter(this);
}

void CanvasPage::setView(QWidget *view) {
  view_ = view;
  view_->lower();
  setReady(false);
}

void CanvasPage::setReady(bool ready) {
  ready_ = ready;
  view_->setVisible(ready);
  bar_->setVisible(ready);
  scale_->setVisible(ready && hasScale_);
  empty_->setVisible(!ready);
  if (!ready) {
    readout_->hide();
    note_->hide();
  }
  place();
}

void CanvasPage::setBusy(bool busy) { spinner_->setVisible(busy && ready_); }

void CanvasPage::place() {
  if (view_ != nullptr)
    view_->setGeometry(rect());
  empty_->setGeometry(rect());
  bar_->move(std::max(kMargin, width() - bar_->width() - kMargin), kMargin);
  spinner_->move(std::max(kMargin, bar_->x() - spinner_->width() - 10), kMargin + 9);
  const bool beside = note_->width() + bar_->width() + 3 * kMargin <= width();
  note_->move(kMargin, beside ? kMargin + 4 : kMargin + bar_->height() + 6);
  // the colour scale moves up when it would cover the value under the cursor
  readout_->move(kMargin, height() - readout_->height() - kMargin);
  const bool collide = readout_->isVisible() && readout_->width() + scale_->width() + 3 * kMargin > width();
  scale_->move(width() - scale_->width() - kMargin,
               height() - scale_->height() - kMargin - (collide ? readout_->height() + 6 : 0));
}

void CanvasPage::resizeEvent(QResizeEvent *event) {
  QWidget::resizeEvent(event);
  place();
}

bool CanvasPage::eventFilter(QObject *object, QEvent *event) {
  if (event->type() == QEvent::Resize || event->type() == QEvent::Show || event->type() == QEvent::Hide)
    place();
  return QWidget::eventFilter(object, event);
}

// ---------------------------------------------------------------------------
// Map

class MapPage : public CanvasPage {
  Q_OBJECT
 public:
  MapPage(AppController *app, QWidget *parent) : CanvasPage(parent), app_(app), project_(app->projectModel()) {
    map_ = new MapView(this);
    map_->setObjectName(QStringLiteral("mapView"));
    setView(map_);
    bar_->addButton(QStringLiteral("scan"), tr("Fit to the data (double click)"), [this]() { map_->fitAll(); });
    bar_->addButton(QStringLiteral("zoom-in"), tr("Zoom in"), [this]() { map_->zoomBy(1.5); });
    bar_->addButton(QStringLiteral("zoom-out"), tr("Zoom out"), [this]() { map_->zoomBy(1.0 / 1.5); });
    bar_->addSeparator();
    IconButton *tracks = bar_->addButton(QStringLiteral("route"), tr("Survey lines"),
                                         [this]() { map_->setShowTracks(!map_->showTracks()); });
    IconButton *layers = bar_->addButton(QStringLiteral("layers"), tr("Grid layers"),
                                         [this]() { map_->setShowLayers(!map_->showLayers()); });
    for (IconButton *b : {tracks, layers}) {
      b->setCheckable(true);
      b->setChecked(true);
    }
    connect(map_, &MapView::lineClicked, this, [this](const QString &id, int modifiers) {
      if (id.isEmpty()) {
        if (modifiers == 0)
          project_->clearSelection();
        return;
      }
      project_->select(id, (modifiers & Qt::ControlModifier) ? 1 : (modifiers & Qt::ShiftModifier) ? 2 : 0);
    });
    connect(map_, &MapView::cursorChanged, this, &MapPage::showCursor);
    connect(map_, &MapView::contentChanged, this, &MapPage::refresh);
    connect(project_, &ProjectViewModel::projectChanged, this, &MapPage::refresh);
    connect(project_, &ProjectViewModel::linesChanged, this, &MapPage::refresh);
    connect(project_, &ProjectViewModel::mapChanged, this, &MapPage::refresh);
    connect(project_, &ProjectViewModel::selectionChanged, map_, qOverload<>(&QWidget::update));
    connect(empty_, &EmptyState::triggered, this,
            [this]() { app_->trigger(project_->isOpen() ? QStringLiteral("ui:addData") : QStringLiteral("ui:newProject")); });
    map_->setProject(project_);
    refresh();
  }

 private:
  void showCursor() {
    note_->setReadout(map_->hoverLine());
    if (!map_->cursorInside()) {
      readout_->setReadout(QString());
      return;
    }
    QString text = tr("lon %1  lat %2").arg(formatNumber(map_->cursorLon(), 6), formatNumber(map_->cursorLat(), 6));
    const QVariantMap value = map_->cursorValue();
    if (value.contains(QStringLiteral("z")))
      text += QStringLiteral("  z %1 %2").arg(formatNumber(value.value(QStringLiteral("z")), 2),
                                             value.value(QStringLiteral("units")).toString());
    readout_->setReadout(text);
  }

  void refresh() {
    const bool content = map_->hasContent();
    if (!project_->isOpen())
      empty_->setContent(QStringLiteral("map"), tr("No project open"),
                         tr("Create a project, add survey lines and see their tracks and the grids made from them here."),
                         tr("New project…"));
    else if (project_->lineCount() == 0)
      empty_->setContent(QStringLiteral("map"), tr("Add survey data"),
                         tr("Add swath files or a whole folder. Tracks appear as soon as the navigation has been read."),
                         tr("Add survey data…"));
    else if (project_->mapBusy())
      empty_->setBusy(tr("Reading the navigation…"));
    else
      empty_->setContent(QStringLiteral("map"), tr("No navigation yet"),
                         tr("The navigation of the survey lines is read in the background (see Jobs)."));
    setReady(content);
    setBusy(project_->mapBusy());
  }

  AppController *app_;
  ProjectViewModel *project_;
  MapView *map_;
};

// ---------------------------------------------------------------------------
// Grid

GridCanvas::GridCanvas(GridViewModel *grid, QWidget *parent) : QWidget(parent), grid_(grid) {
  setMouseTracking(true);
  connect(grid, &GridViewModel::imageChanged, this, qOverload<>(&QWidget::update));
  connect(grid, &GridViewModel::viewChanged, this, qOverload<>(&QWidget::update));
}

QRectF GridCanvas::imageRect() const {
  if (!grid_ || grid_->imageWidth() == 0)
    return QRectF();
  QSizeF size(grid_->imageWidth(), grid_->imageHeight());
  size.scale(QSizeF(this->size()) * grid_->viewZoom(), Qt::KeepAspectRatio);
  return QRectF(QPointF((width() - size.width()) / 2.0 + grid_->viewPanX(),
                        (height() - size.height()) / 2.0 + grid_->viewPanY()),
                size);
}

void GridCanvas::fitView() {
  if (!grid_)
    return;
  grid_->setViewZoom(1.0);
  grid_->setViewPanX(0.0);
  grid_->setViewPanY(0.0);
}

void GridCanvas::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.fillRect(rect(), Theme::colors().canvas);
  if (!grid_ || grid_->image().isNull())
    return;
  // cells stay sharp when magnified
  p.setRenderHint(QPainter::SmoothPixmapTransform, grid_->viewZoom() < 3.0);
  p.drawImage(imageRect(), grid_->image());
}

void GridCanvas::mousePressEvent(QMouseEvent *event) {
  last_ = event->position();
  if (event->button() == Qt::LeftButton || event->button() == Qt::MiddleButton)
    setCursor(Qt::ClosedHandCursor);
}

void GridCanvas::mouseReleaseEvent(QMouseEvent *) { unsetCursor(); }

void GridCanvas::mouseMoveEvent(QMouseEvent *event) {
  if (!grid_)
    return;
  const QPointF p = event->position();
  if (event->buttons() & (Qt::LeftButton | Qt::MiddleButton)) {
    grid_->setViewPanX(grid_->viewPanX() + p.x() - last_.x());
    grid_->setViewPanY(grid_->viewPanY() + p.y() - last_.y());
  }
  last_ = p;
  const QRectF r = imageRect();
  if (r.width() > 0.0 && r.height() > 0.0)
    grid_->probe((p.x() - r.left()) / r.width(), (p.y() - r.top()) / r.height());
}

void GridCanvas::mouseDoubleClickEvent(QMouseEvent *) { fitView(); }

void GridCanvas::wheelEvent(QWheelEvent *event) {
  if (!grid_ || event->angleDelta().y() == 0)
    return;
  const double zoom = grid_->viewZoom();
  const double wanted = std::clamp(zoom * std::pow(1.2, event->angleDelta().y() / 120.0), 0.5, 40.0);
  // keep the point under the cursor fixed
  const double cx = event->position().x() - width() / 2.0 - grid_->viewPanX();
  const double cy = event->position().y() - height() / 2.0 - grid_->viewPanY();
  grid_->setViewPanX(grid_->viewPanX() - cx * (wanted / zoom - 1.0));
  grid_->setViewPanY(grid_->viewPanY() - cy * (wanted / zoom - 1.0));
  grid_->setViewZoom(wanted);
}

void GridCanvas::leaveEvent(QEvent *) {
  if (grid_)
    grid_->clearProbe();
}

class GridPage : public CanvasPage {
  Q_OBJECT
 public:
  GridPage(AppController *app, GridViewModel *grid, QWidget *parent) : CanvasPage(parent), app_(app), grid_(grid) {
    canvas_ = new GridCanvas(grid, this);
    canvas_->setObjectName(QStringLiteral("gridView"));
    hasScale_ = true;
    setView(canvas_);
    layer_ = new Select(bar_);
    layer_->setObjectName(QStringLiteral("gridLayer"));
    layer_->setItems({tr("Surface"), tr("Data count per cell"), tr("Standard deviation")});
    layer_->setAccessibleName(tr("Layer"));
    bar_->addWidget(layer_);
    hatch_ = bar_->addButton(QStringLiteral("grid-3x3"), tr("Hatch the interpolated cells"),
                             [this]() { grid_->setShowInterpolated(hatch_->isChecked()); });
    hatch_->setCheckable(true);
    bar_->addButton(QStringLiteral("scan"), tr("Fit to view (double click)"), [this]() { canvas_->fitView(); });
    bar_->addButton(QStringLiteral("rotate-3d"), tr("Open in 3D (beside this view)"),
                    [this]() { app_->openTerrain(grid_->path(), 1); });
    connect(layer_, &Select::activated, this, [this](int index) { grid_->setLayer(index); });
    connect(empty_, &EmptyState::triggered, this, [this]() { app_->trigger(QStringLiteral("ui:openFile")); });
    connect(grid_, &GridViewModel::stateChanged, this, &GridPage::refresh);
    connect(grid_, &GridViewModel::optionsChanged, this, &GridPage::refresh);
    connect(grid_, &GridViewModel::probeChanged, this, &GridPage::showProbe);
    refresh();
  }

 private:
  void refresh() {
    const QVariantMap info = grid_->info();
    if (grid_->busy() && !grid_->loaded())
      empty_->setBusy(tr("Reading %1…").arg(grid_->fileName()));
    else if (!grid_->error().isEmpty())
      empty_->setContent(QStringLiteral("triangle-alert"), tr("The grid could not be read"), grid_->error(),
                         tr("Open grid…"));
    else
      empty_->setContent(QStringLiteral("mountain"), tr("View a bathymetry grid"),
                         tr("Open a GMT grid (.grd, .nc) such as the output of mbgrid or mbmosaic to display it as "
                            "colour shaded relief."),
                         tr("Open grid…"));
    layer_->setVisible(grid_->hasQualityGrids());
    layer_->setCurrentIndex(grid_->layer());
    hatch_->setVisible(grid_->hasQualityGrids() && grid_->layer() == 0);
    hatch_->setChecked(grid_->showInterpolated());
    const bool range = !grid_->autoRange();
    scale_->setScale(grid_->legend(), formatNumber(range ? grid_->rangeMin() : number(info, "zmin"), 1),
                     formatNumber(range ? grid_->rangeMax() : number(info, "zmax"), 1) + QLatin1Char(' ') +
                         info.value(QStringLiteral("zUnits")).toString());
    setReady(grid_->loaded());
    setBusy(grid_->busy());
  }

  void showProbe() {
    QString text = grid_->statusText();
    const QVariantMap p = grid_->lastProbe();
    if (p.contains(QStringLiteral("count")))
      text += QStringLiteral("  ") + tr("n %1").arg(p.value(QStringLiteral("count")).toString());
    if (p.contains(QStringLiteral("stddev")))
      text += QStringLiteral("  ") + tr("σ %1").arg(formatNumber(p.value(QStringLiteral("stddev")), 2));
    if (p.value(QStringLiteral("interpolated")).toBool())
      text += QStringLiteral("  ") + tr("(interpolated)");
    readout_->setReadout(text);
  }

  AppController *app_;
  GridViewModel *grid_;
  GridCanvas *canvas_;
  Select *layer_;
  IconButton *hatch_ = nullptr;
};

// ---------------------------------------------------------------------------
// 3D terrain

class TerrainPage : public CanvasPage {
  Q_OBJECT
 public:
  TerrainPage(AppController *, TerrainViewModel *terrain, QWidget *parent) : CanvasPage(parent), terrain_(terrain) {
    auto *view = new TerrainView(this);
    view->setObjectName(QStringLiteral("terrainView"));
    hasScale_ = true;
    setView(view);
    bar_->setObjectName(QStringLiteral("terrainToolbar"));
    tools_ = new Segmented(bar_);
    tools_->addIcon(QStringLiteral("rotate-3d"), tr("Navigate: orbit (left), pan (right), zoom (wheel)"));
    tools_->addIcon(QStringLiteral("ruler"), tr("Measure the distance between two points"));
    tools_->addIcon(QStringLiteral("chart-spline"), tr("Profile between two points"));
    bar_->addWidget(tools_);
    bar_->addSeparator();
    const QStringList names = {tr("Top"), tr("Front"), tr("Side")};
    for (int i = 0; i < names.size(); i++) {
      auto *b = new Button(names[i], Button::Ghost, bar_);
      b->setToolTip(tr("Standard view (key %1)").arg(i + 1));
      connect(b, &QAbstractButton::clicked, this, [this, i]() { terrain_->standardView(i); });
      bar_->addWidget(b);
    }
    bar_->addSeparator();
    perspective_ = bar_->addButton(QStringLiteral("box"), tr("Perspective (key 5)"),
                                   [this]() { terrain_->setPerspective(perspective_->isChecked()); });
    perspective_->setCheckable(true);
    bar_->addButton(QStringLiteral("scan"), tr("Fit the surface (F)"), [this]() { terrain_->fit(); });
    connect(tools_, &Segmented::activated, this, [this](int index) { terrain_->setTool(index); });
    connect(terrain_, &TerrainViewModel::stateChanged, this, &TerrainPage::refresh);
    connect(terrain_, &TerrainViewModel::sceneChanged, this, &TerrainPage::showCamera);
    connect(terrain_, &TerrainViewModel::toolChanged, this, &TerrainPage::refresh);
    connect(terrain_, &TerrainViewModel::probeChanged, this, &TerrainPage::showCamera);
    connect(terrain_, &TerrainViewModel::markersChanged, this, &TerrainPage::showCamera);
    view->setModel(terrain_);
    refresh();
  }

 private:
  void refresh() {
    const QVariantMap info = terrain_->info();
    if (terrain_->busy())
      empty_->setBusy(tr("Reading %1…").arg(terrain_->fileName()));
    else if (!terrain_->error().isEmpty())
      empty_->setContent(QStringLiteral("triangle-alert"), tr("The grid could not be read"), terrain_->error());
    else
      empty_->setContent(QStringLiteral("box"), tr("3D terrain view"),
                         tr("Open a grid of the project in 3D from its menu or from the grid view."));
    tools_->setCurrentIndex(terrain_->tool());
    perspective_->setChecked(terrain_->perspective());
    scale_->setScale(terrain_->legend(), formatNumber(info.value(QStringLiteral("zmin")), 1),
                     formatNumber(info.value(QStringLiteral("zmax")), 1) + QLatin1Char(' ') +
                         info.value(QStringLiteral("zUnits")).toString());
    setReady(terrain_->loaded());
    setBusy(terrain_->busy());
    showCamera();
  }

  void showCamera() {
    if (!terrain_->loaded())
      return;
    perspective_->setChecked(terrain_->perspective());
    // what is under the cursor, else where the camera looks from
    const QString probe = terrain_->statusText();
    readout_->setReadout(!probe.isEmpty() ? probe
                                          : tr("azimuth %1°  elevation %2°  ×%3")
                                                .arg(formatNumber(terrain_->yaw(), 0), formatNumber(terrain_->pitch(), 0),
                                                     formatNumber(terrain_->exaggeration(), 1)));
    const QVariantMap m = terrain_->measurement();
    if (m.contains(QStringLiteral("horizontal")))
      note_->setReadout(tr("A–B  %1 m horizontal  ·  Δz %2 m  ·  slope %3°")
                            .arg(formatNumber(m.value(QStringLiteral("horizontal")), 1),
                                 formatNumber(m.value(QStringLiteral("dz")), 2),
                                 formatNumber(m.value(QStringLiteral("slopeDegrees")), 1)));
    else
      note_->setReadout(terrain_->tool() > 0 ? tr("Click two points on the surface.") : QString());
  }

  TerrainViewModel *terrain_;
  Segmented *tools_;
  IconButton *perspective_ = nullptr;
};

// ---------------------------------------------------------------------------
// Sounding editor: the soundings in 3D, and the current ping below them. The
// views are linked: a click on a sounding (navigate tool) shows its ping, and
// the beams of that ping are highlighted in 3D.

class EditorCloud : public CanvasPage {
  Q_OBJECT
 public:
  EditorCloud(SoundingEditorModel *editor, QWidget *parent) : CanvasPage(parent), editor_(editor) {
    auto *view = new PointCloudView(this);
    view->setObjectName(QStringLiteral("pointCloudView"));
    hasScale_ = true;
    setView(view);
    bar_->setObjectName(QStringLiteral("editorToolbar"));
    tools_ = new Segmented(bar_);
    tools_->addIcon(QStringLiteral("rotate-3d"), tr("Navigate: orbit, pan, zoom; a click shows the ping"));
    tools_->addIcon(QStringLiteral("square-dashed-mouse-pointer"), tr("Select with a rectangle"));
    tools_->addIcon(QStringLiteral("lasso-select"), tr("Select with a lasso"));
    tools_->addIcon(QStringLiteral("brush"), tr("Select with a brush"));
    tools_->addIcon(QStringLiteral("mouse-pointer-click"), tr("Select single soundings"));
    bar_->addWidget(tools_);
    brush_ = new Slider(bar_);
    brush_->setRange(4, 120);
    brush_->setFixedWidth(80);
    brush_->setToolTip(tr("Brush size"));
    brush_->setAccessibleName(tr("Brush size"));
    bar_->addWidget(brush_);
    // how a selection combines with the one before
    modes_ = new Segmented(bar_);
    modes_->addIcon(QStringLiteral("square"), tr("Replace the selection"));
    modes_->addIcon(QStringLiteral("square-plus"), tr("Add to the selection (Shift)"));
    modes_->addIcon(QStringLiteral("square-minus"), tr("Remove from the selection (Ctrl)"));
    bar_->addSeparator();
    bar_->addWidget(modes_);
    bar_->addSeparator();
    flag_ = bar_->addButton(QStringLiteral("flag"), tr("Flag the selected soundings (Del)"),
                            [this]() { editor_->flagSelected(); });
    unflag_ = bar_->addButton(QStringLiteral("flag-off"), tr("Unflag the selected soundings (Ctrl+U)"),
                              [this]() { editor_->unflagSelected(); });
    undo_ = bar_->addButton(QStringLiteral("undo-2"), tr("Undo (Ctrl+Z)"), [this]() { editor_->undo(); });
    redo_ = bar_->addButton(QStringLiteral("redo-2"), tr("Redo (Ctrl+Y)"), [this]() { editor_->redo(); });
    bar_->addSeparator();
    save_ = new Button(tr("Save"), Button::Primary, bar_);
    save_->setObjectName(QStringLiteral("saveEdits"));
    bar_->addWidget(save_);
    connect(save_, &QAbstractButton::clicked, this, [this]() { editor_->save(); });
    connect(tools_, &Segmented::activated, this, [this](int index) { editor_->setTool(index); });
    connect(modes_, &Segmented::activated, this, [this](int index) { editor_->setSelectionMode(index); });
    connect(brush_, &QSlider::valueChanged, this, [this](int value) { editor_->setBrushRadius(value); });
    for (const auto signal : {&SoundingEditorModel::stateChanged, &SoundingEditorModel::toolChanged,
                              &SoundingEditorModel::countsChanged, &SoundingEditorModel::selectionChanged,
                              &SoundingEditorModel::historyChanged})
      connect(editor_, signal, this, &EditorCloud::refresh);
    connect(editor_, &SoundingEditorModel::probeChanged, this,
            [this]() { readout_->setReadout(editor_->statusText()); });
    view->setModel(editor_);
    refresh();
  }

 private:
  void refresh() {
    if (editor_->busy())
      empty_->setBusy(tr("Reading the soundings and their saved edits…"));
    else if (!editor_->error().isEmpty())
      empty_->setContent(QStringLiteral("triangle-alert"), tr("The soundings could not be read"), editor_->error());
    else
      empty_->setContent(QStringLiteral("pencil"), tr("Sounding editor"),
                         tr("Select survey lines and open them in the sounding editor."));
    tools_->setCurrentIndex(editor_->tool());
    modes_->setCurrentIndex(editor_->selectionMode());
    brush_->setVisible(editor_->tool() == 3);
    {
      const QSignalBlocker block(brush_);
      brush_->setValue(editor_->brushRadius());
    }
    const bool selected = editor_->selectedCount() > 0;
    flag_->setEnabled(selected);
    unflag_->setEnabled(selected);
    undo_->setEnabled(editor_->canUndo());
    redo_->setEnabled(editor_->canRedo());
    const int edits = editor_->editCount();
    save_->setText(editor_->saving() ? tr("Saving…") : edits > 0 ? tr("Save %1 edits").arg(edits) : tr("Save"));
    save_->setEnabled(edits > 0 && !editor_->saving());
    save_->updateGeometry();
    hasScale_ = editor_->colorMode() == 0;
    scale_->setScale(editor_->legend(), formatNumber(editor_->depthMin(), 0) + QStringLiteral(" m"),
                     formatNumber(editor_->depthMax(), 0) + QStringLiteral(" m"));
    setReady(editor_->loaded());
  }

  SoundingEditorModel *editor_;
  Segmented *tools_, *modes_;
  Slider *brush_;
  IconButton *flag_, *unflag_, *undo_, *redo_;
  Button *save_;
};

class EditorPage : public QWidget {
  Q_OBJECT
 public:
  EditorPage(SoundingEditorModel *editor, QWidget *parent) : QWidget(parent), editor_(editor) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *split = new QSplitter(Qt::Vertical, this);
    split->setHandleWidth(1);
    split->setChildrenCollapsible(false);
    layout->addWidget(split);
    cloud_ = new EditorCloud(editor, split);
    cloud_->setMinimumHeight(150);
    ping_ = new QWidget(split);
    setRegion(ping_, "surface");
    ping_->setMinimumHeight(120);
    auto *column = new QVBoxLayout(ping_);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 4, 12, 0);
    header->setSpacing(2);
    for (const int step : {-1, 1}) {
      auto *b = new IconButton(step < 0 ? QStringLiteral("chevron-left") : QStringLiteral("chevron-right"),
                               step < 0 ? tr("Previous ping (Page Up)") : tr("Next ping (Page Down)"), ping_);
      b->setExtent(24, 15);
      connect(b, &QAbstractButton::clicked, this, [this, step]() { editor_->stepPing(step); });
      header->addWidget(b);
    }
    info_ = new ElidedLabel(QString(), ping_);
    info_->setTextFont(Theme::font(12));
    header->addSpacing(4);
    header->addWidget(info_, 1);
    header->addWidget(label(tr("Click a beam to flag or unflag it"), "faint", ping_));
    column->addLayout(header);
    auto *beams = new PingView(ping_);
    beams->setObjectName(QStringLiteral("pingView"));
    beams->setModel(editor);
    column->addWidget(beams, 1);
    split->setStretchFactor(0, 1);
    split->setSizes({600, 190});
    connect(editor_, &SoundingEditorModel::pingChanged, this, &EditorPage::refresh);
    connect(editor_, &SoundingEditorModel::stateChanged, this, &EditorPage::refresh);
    refresh();
  }

 private:
  void refresh() {
    ping_->setVisible(editor_->loaded());
    const QVariantMap p = editor_->pingInfo();
    info_->setText(p.contains(QStringLiteral("index"))
                       ? tr("%1 · ping %2 of %3 · %4")
                             .arg(p.value(QStringLiteral("line")).toString(), p.value(QStringLiteral("number")).toString(),
                                  p.value(QStringLiteral("pings")).toString(), p.value(QStringLiteral("time")).toString())
                       : QString());
  }

  SoundingEditorModel *editor_;
  EditorCloud *cloud_;
  QWidget *ping_;
  ElidedLabel *info_;
};

// ---------------------------------------------------------------------------
// Figure

FigureCanvas::FigureCanvas(QWidget *parent) : QWidget(parent) {}

void FigureCanvas::setImage(const QImage &image) {
  image_ = image;
  update();
}

void FigureCanvas::fitView() {
  zoom_ = 1.0;
  pan_ = QPointF();
  update();
}

void FigureCanvas::zoomBy(double factor, const QPointF &fixed) {
  const double wanted = std::clamp(zoom_ * factor, 0.25, 16.0);
  const QPointF c = fixed - QPointF(width() / 2.0, height() / 2.0) - pan_;
  pan_ -= c * (wanted / zoom_ - 1.0);
  zoom_ = wanted;
  update();
}

void FigureCanvas::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.fillRect(rect(), Theme::colors().canvas);
  if (image_.isNull())
    return;
  QSizeF size(image_.size());
  size.scale(QSizeF(width() - 32, height() - 32) * zoom_, Qt::KeepAspectRatio);
  const QRectF target(QPointF((width() - size.width()) / 2.0, (height() - size.height()) / 2.0) + pan_, size);
  p.setRenderHint(QPainter::SmoothPixmapTransform, true);
  // a strongly reduced picture is scaled in steps, or its thin lines vanish
  const double scale = size.width() * devicePixelRatioF() / image_.width();
  if (scale < 0.6)
    p.drawImage(target, image_.scaled((size * devicePixelRatioF()).toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
  else
    p.drawImage(target, image_);
}

void FigureCanvas::mousePressEvent(QMouseEvent *event) { last_ = event->position(); }

void FigureCanvas::mouseMoveEvent(QMouseEvent *event) {
  pan_ += event->position() - last_;
  last_ = event->position();
  update();
}

void FigureCanvas::mouseDoubleClickEvent(QMouseEvent *) { fitView(); }

void FigureCanvas::wheelEvent(QWheelEvent *event) {
  if (event->angleDelta().y() != 0)
    zoomBy(std::pow(1.2, event->angleDelta().y() / 120.0), event->position());
}

class FigurePage : public CanvasPage {
  Q_OBJECT
 public:
  FigurePage(AppController *app, const QString &assetId, QWidget *parent)
      : CanvasPage(parent), app_(app), assetId_(assetId) {
    canvas_ = new FigureCanvas(this);
    canvas_->setObjectName(QStringLiteral("figureImage"));
    setView(canvas_);
    const auto centre = [this]() { return QPointF(canvas_->width() / 2.0, canvas_->height() / 2.0); };
    bar_->addButton(QStringLiteral("scan"), tr("Fit to view (double click)"), [this]() { canvas_->fitView(); });
    bar_->addButton(QStringLiteral("zoom-in"), tr("Zoom in"), [this, centre]() { canvas_->zoomBy(1.25, centre()); });
    bar_->addButton(QStringLiteral("zoom-out"), tr("Zoom out"), [this, centre]() { canvas_->zoomBy(0.8, centre()); });
    connect(empty_, &EmptyState::triggered, this, [this]() { app_->openPath(path_); });
    connect(app_->projectModel(), &ProjectViewModel::mapChanged, this, &FigurePage::refresh);
    refresh();
  }

 private:
  void refresh() {
    path_ = app_->projectModel()->productPath(assetId_);
    const QFileInfo file(path_);
    // the same file is read again only when it was written again
    if (path_ != shownPath_ || file.lastModified() != shownTime_) {
      shownPath_ = path_;
      shownTime_ = file.lastModified();
      canvas_->setImage(path_.endsWith(QLatin1String(".png"), Qt::CaseInsensitive) ? QImage(path_) : QImage());
    }
    if (path_.isEmpty())
      empty_->setContent(QStringLiteral("image"), tr("The figure is not in the project"), tr("It may have been removed."));
    else
      empty_->setContent(QStringLiteral("image"), tr("No preview"),
                         tr("The figure was written as %1; open it with another program.").arg(file.fileName()),
                         tr("Open the file"));
    setReady(!canvas_->isNull());
  }

  AppController *app_;
  QString assetId_, path_, shownPath_;
  QDateTime shownTime_;
  FigureCanvas *canvas_;
};

// ---------------------------------------------------------------------------

QWidget *createMapPage(AppController *app, QWidget *parent) { return new MapPage(app, parent); }

QWidget *createGridPage(AppController *app, QObject *document, QWidget *parent) {
  auto *grid = qobject_cast<GridViewModel *>(document);
  return grid != nullptr ? new GridPage(app, grid, parent) : nullptr;
}

QWidget *createTerrainPage(AppController *app, QObject *document, QWidget *parent) {
  auto *terrain = qobject_cast<TerrainViewModel *>(document);
  return terrain != nullptr ? new TerrainPage(app, terrain, parent) : nullptr;
}

QWidget *createEditorPage(AppController *, QObject *document, QWidget *parent) {
  auto *editor = qobject_cast<SoundingEditorModel *>(document);
  return editor != nullptr ? new EditorPage(editor, parent) : nullptr;
}

QWidget *createFigurePage(AppController *app, const QString &assetId, QWidget *parent) {
  return new FigurePage(app, assetId, parent);
}

}  // namespace mbstudio::ui

#include "CanvasPages.moc"
