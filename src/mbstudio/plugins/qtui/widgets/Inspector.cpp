#include "Inspector.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QLocale>
#include <QPainter>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "Controls.h"
#include "Theme.h"
#include "TrackPlot.h"
#include "viewmodels/AppController.h"
#include "viewmodels/GridViewModel.h"
#include "viewmodels/ProcessingViewModel.h"
#include "viewmodels/ProjectViewModel.h"
#include "viewmodels/SoundingEditorModel.h"
#include "viewmodels/SwathViewModel.h"
#include "viewmodels/TerrainViewModel.h"
#include "viewmodels/WorkspaceModel.h"

namespace mbstudio::ui {

namespace {

QVariant get(const QVariantMap &map, const char *key) { return map.value(QString::fromLatin1(key)); }

QString span(const QVariant &low, const QVariant &high, int decimals, const QString &unit = QString()) {
  if (!low.isValid() || !high.isValid())
    return QString();
  return formatNumber(low, decimals) + QStringLiteral(" … ") + formatNumber(high, decimals) +
         (unit.isEmpty() ? QString() : QLatin1Char(' ') + unit);
}

// The one or two main actions of a panel; the others are icons next to its title.
QHBoxLayout *buttonRow(std::initializer_list<QWidget *> buttons) {
  auto *row = new QHBoxLayout;
  row->setSpacing(6);
  for (QWidget *b : buttons)
    row->addWidget(b);
  row->addStretch(1);
  return row;
}

}  // namespace

// ---------------------------------------------------------------------------
// Processing form

ProcessingForm::ProcessingForm(AppController *app, QWidget *parent)
    : QWidget(parent), app_(app), model_(app->processingModel()) {
  setRegion(this, "chrome");
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);

  auto *header = new QHBoxLayout;
  header->setContentsMargins(16, 6, 8, 2);
  header->setSpacing(1);
  title_ = new ElidedLabel(QString(), this);
  title_->setTextFont(Theme::font(13, QFont::DemiBold));
  header->addWidget(title_, 1);
  auto *reset = new IconButton(QStringLiteral("rotate-ccw"), tr("Default values"), this);
  auto *close = new IconButton(QStringLiteral("x"), tr("Close"), this);
  close->setObjectName(QStringLiteral("closePanel"));
  for (IconButton *b : {reset, close}) {
    b->setExtent(26, 15);
    header->addWidget(b);
  }
  layout->addLayout(header);
  connect(reset, &QAbstractButton::clicked, model_, &ProcessingViewModel::resetDefaults);
  connect(close, &QAbstractButton::clicked, this, &ProcessingForm::closeRequested);

  panel_ = new ScrollPanel(this);
  panel_->body()->setContentsMargins(16, 4, 6, 16);
  panel_->body()->setSpacing(10);
  layout->addWidget(panel_, 1);

  // what the step works on
  lines_ = new QWidget(panel_->widget());
  auto *lines = new QHBoxLayout(lines_);
  lines->setContentsMargins(0, 0, 0, 0);
  lines->setSpacing(8);
  lines->addWidget(new Glyph(QStringLiteral("route"), 14, lines_));
  linesText_ = new ElidedLabel(QString(), lines_);
  lines->addWidget(linesText_, 1);
  panel_->body()->addWidget(lines_);
  fieldLayout_ = new QVBoxLayout;
  fieldLayout_->setSpacing(10);
  panel_->body()->addLayout(fieldLayout_);

  // the exact commands, for those who want to see them
  commands_ = new Section(tr("Commands"), panel_->widget());
  commands_->setObjectName(QStringLiteral("commandSection"));
  commands_->setExpanded(app->uiValue(QStringLiteral("section/commands"), false).toBool());
  connect(commands_, &Section::toggled, this,
          [this](bool expanded) { app_->setUiValue(QStringLiteral("section/commands"), expanded); });
  preview_ = new CodeBlock(commands_);
  preview_->setObjectName(QStringLiteral("commandPreview"));
  commands_->addWidget(preview_);
  outputs_ = new QWidget(commands_);
  auto *outputLayout = new QVBoxLayout(outputs_);
  outputLayout->setContentsMargins(0, 6, 0, 0);
  outputLayout->setSpacing(2);
  commands_->addWidget(outputs_);
  panel_->body()->addWidget(commands_);
  panel_->body()->addStretch(1);

  // what to expect, what is wrong, and the one action
  layout->addWidget(separator(Qt::Horizontal, this));
  auto *footer = new QVBoxLayout;
  footer->setContentsMargins(16, 10, 16, 14);
  footer->setSpacing(8);
  messages_ = new QWidget(this);
  auto *messageLayout = new QVBoxLayout(messages_);
  messageLayout->setContentsMargins(0, 0, 0, 0);
  messageLayout->setSpacing(6);
  footer->addWidget(messages_);
  run_ = new Button(tr("Run"), Button::Primary, this);
  run_->setObjectName(QStringLiteral("runProcessing"));
  footer->addWidget(run_);
  layout->addLayout(footer);
  connect(run_, &QAbstractButton::clicked, model_, [this]() { model_->run(); });

  connect(model_, &ProcessingViewModel::kindChanged, this, &ProcessingForm::rebuild);
  connect(model_, &ProcessingViewModel::parametersChanged, this, &ProcessingForm::refreshValues);
  connect(model_, &ProcessingViewModel::previewChanged, this, &ProcessingForm::refreshPreview);
  connect(app->projectModel(), &ProjectViewModel::selectionChanged, this, &ProcessingForm::refreshSelection);
  connect(app->projectModel(), &ProjectViewModel::linesChanged, this, &ProcessingForm::refreshSelection);
  connect(app->projectModel(), &ProjectViewModel::mapChanged, this, &ProcessingForm::refreshValues);
  rebuild();
}

void ProcessingForm::rebuild() {
  fields_.clear();
  clearLayout(fieldLayout_);
  title_->setText(model_->title());
  title_->setToolTip(model_->description());
  if (!model_->description().isEmpty())
    fieldLayout_->addWidget(paragraph(model_->description(), "muted", panel_->widget()));
  for (const QVariant &f : model_->fields())
    addField(f.toMap());
  refreshValues();
  refreshPreview();
}

void ProcessingForm::addField(const QVariantMap &schema) {
  const QString key = get(schema, "key").toString();
  const QString type = get(schema, "type").toString();
  const QString text = get(schema, "label").toString();
  const QString help = get(schema, "help").toString();
  QWidget *in = panel_->widget();
  Field field;
  field.schema = schema;
  const auto set = [this, key](const QVariant &value) { model_->setValue(key, value); };

  if (type == QLatin1String("section")) {
    auto *box = new QWidget(in);
    auto *column = new QVBoxLayout(box);
    column->setContentsMargins(0, 8, 0, 0);
    column->addWidget(label(text, "strong", box));
    field.row = box;
  } else if (type == QLatin1String("number") || type == QLatin1String("integer")) {
    auto *box = new QWidget(in);
    auto *row = new QHBoxLayout(box);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    QLabel *caption = label(text, "", box);
    caption->setWordWrap(true);
    row->addWidget(caption, 1);
    if (!help.isEmpty()) {
      auto *hint = new Glyph(QStringLiteral("info"), 13, box);
      hint->setToolTip(QStringLiteral("<p>%1</p>").arg(help.toHtmlEscaped()));
      row->addWidget(hint);
    }
    auto *edit = new NumberEdit(type == QLatin1String("integer"), box);
    if (schema.contains(QStringLiteral("min")) || schema.contains(QStringLiteral("max")))
      edit->setRange(schema.value(QStringLiteral("min"), -1e12).toDouble(), schema.value(QStringLiteral("max"), 1e12).toDouble());
    edit->setUnit(get(schema, "unit").toString());
    edit->setFixedWidth(116);
    edit->setAccessibleName(text);
    row->addWidget(edit);
    connect(edit, &NumberEdit::valueEdited, this, [set](double value) { set(value); });
    field.row = box;
    field.control = edit;
  } else if (type == QLatin1String("bool")) {
    auto *control = new Switch(text, in);
    connect(control, &QAbstractButton::clicked, this, [set](bool on) { set(on); });
    field.row = field.control = control;
  } else {
    QWidget *control = nullptr;
    if (type == QLatin1String("enum")) {
      auto *select = new Select(in);
      connect(select, &Select::activated, this, [this, key, set](int index) {
        const QVariantList options = fields_.value(key).options;
        if (index >= 0 && index < options.size())
          set(options[index].toMap().value(QStringLiteral("value")));
      });
      control = select;
    } else if (type == QLatin1String("file")) {
      auto *path = new PathEdit(PathEdit::File, text, in);
      path->edit()->setPlaceholderText(tr("none"));
      path->edit()->setClearButtonEnabled(false);
      connect(path, &PathEdit::pathEdited, this, [set](const QString &p) { set(p); });
      control = path;
    } else {
      auto *edit = new QLineEdit(in);
      connect(edit, &QLineEdit::editingFinished, this, [this, key, edit, set]() {
        if (edit->text() != model_->value(key).toString())
          set(edit->text());
      });
      control = edit;
    }
    field.row = labelled(text, control, in);
    field.control = control;
  }
  if (field.control != nullptr) {
    field.control->setObjectName(QStringLiteral("param_") + key);
    if (!help.isEmpty())
      field.control->setToolTip(QStringLiteral("<p>%1</p>").arg(help.toHtmlEscaped()));
  }
  fieldLayout_->addWidget(field.row);
  fields_.insert(key, field);
}

void ProcessingForm::refreshValues() {
  // clearLayout deletes widgets later, so only the current ones are touched
  for (auto it = fields_.begin(); it != fields_.end(); ++it) {
    Field &f = it.value();
    const QString type = get(f.schema, "type").toString();
    f.row->setVisible(model_->fieldVisible(it.key()));
    if (f.control == nullptr)
      continue;
    const QVariant value = model_->value(it.key());
    if (auto *number = qobject_cast<NumberEdit *>(f.control)) {
      if (!number->hasFocus() || number->value() != value.toDouble())
        number->setValue(value.toDouble());
    } else if (auto *toggle = qobject_cast<Switch *>(f.control)) {
      toggle->setChecked(value.toBool());
    } else if (auto *select = qobject_cast<Select *>(f.control)) {
      f.options = f.schema.contains(QStringLiteral("options")) ? get(f.schema, "options").toList() : model_->options(it.key());
      QStringList labels;
      int current = -1;
      for (int i = 0; i < f.options.size(); i++) {
        const QVariantMap option = f.options[i].toMap();
        labels << get(option, "label").toString();
        if (get(option, "value").toString() == value.toString())
          current = i;
      }
      select->setItems(labels);
      select->setCurrentIndex(current);
    } else if (auto *path = qobject_cast<PathEdit *>(f.control)) {
      path->setPath(value.toString());
    } else if (auto *edit = qobject_cast<QLineEdit *>(f.control)) {
      if (edit->text() != value.toString())
        edit->setText(value.toString());
    }
  }
  // a heading without fields is not shown
  QWidget *heading = nullptr;
  bool used = false;
  for (const QVariant &f : model_->fields()) {
    const QString key = get(f.toMap(), "key").toString();
    if (get(f.toMap(), "type").toString() == QLatin1String("section")) {
      if (heading != nullptr)
        heading->setVisible(used);
      heading = fields_.value(key).row;
      used = false;
    } else {
      used = used || model_->fieldVisible(key);
    }
  }
  if (heading != nullptr)
    heading->setVisible(used);
  refreshSelection();
}

void ProcessingForm::refreshSelection() {
  const ProjectViewModel *project = app_->projectModel();
  lines_->setVisible(model_->kind() != QLatin1String("export") ||
                     model_->value(QStringLiteral("source")).toString() == QLatin1String("soundings"));
  linesText_->setText(project->selectionText());
  lines_->setToolTip(tr("Select lines on the map or in the list to work on some of them only"));
}

void ProcessingForm::refreshPreview() {
  preview_->setText(model_->preview());
  commands_->setVisible(!model_->preview().isEmpty());
  auto *outputs = static_cast<QVBoxLayout *>(outputs_->layout());
  clearLayout(outputs);
  const QStringList files = model_->outputs();
  outputs_->setVisible(!files.isEmpty());
  if (!files.isEmpty()) {
    outputs->addWidget(label(tr("Products"), "muted", outputs_));
    for (const QString &path : files.mid(0, 6)) {
      auto *name = new ElidedLabel(QFileInfo(path).fileName(), outputs_);
      name->setTextFont(Theme::mono(11));
      name->setMode(Qt::ElideMiddle);
      outputs->addWidget(name);
    }
    if (files.size() > 6)
      outputs->addWidget(label(tr("… and %1 more").arg(files.size() - 6), "faint", outputs_));
  }

  auto *messages = static_cast<QVBoxLayout *>(messages_->layout());
  clearLayout(messages);
  const auto message = [this, messages](const QString &text, const char *role, const char *name) {
    QLabel *line = paragraph(text, role, messages_);
    line->setObjectName(QString::fromLatin1(name));
    messages->addWidget(line);
  };
  for (const QString &warning : model_->warnings())
    message(warning, "warning", "processingWarning");
  if (!model_->error().isEmpty())
    message(model_->error(), "danger", "processingError");
  else if (!model_->estimate().isEmpty())
    message(model_->estimate(), "muted", "processingEstimate");
  messages_->setVisible(messages->count() > 0);
  run_->setEnabled(model_->ready());
}

// ---------------------------------------------------------------------------
// Properties of the documents. Each builds its controls once and follows the
// signals of its document.

class DocumentProperties : public QWidget {
  Q_OBJECT
 public:
  DocumentProperties(AppController *app, QWidget *parent) : QWidget(parent), app_(app) {
    body_ = new QVBoxLayout(this);
    body_->setContentsMargins(0, 0, 0, 0);
    body_->setSpacing(8);
  }

 protected:
  TitleRow *title(const QString &path) {
    auto *row = new TitleRow(this);
    row->setTitle(QFileInfo(path).fileName());
    if (!path.isEmpty())
      row->addButton(QStringLiteral("folder-open"), tr("Show in folder"), [this, path]() { app_->showInFolder(path); });
    body_->addWidget(row);
    return row;
  }
  void heading(const QString &text) {
    body_->addSpacing(8);
    body_->addWidget(label(text, "strong", this));
  }
  template <typename Function>
  Switch *toggle(const QString &text, Function function) {
    auto *s = new Switch(text, this);
    connect(s, &QAbstractButton::clicked, this, function);
    body_->addWidget(s);
    return s;
  }
  template <typename Function>
  SliderRow *slider(const QString &text, double low, double high, double step, const QString &format, int decimals,
                    Function function) {
    auto *s = new SliderRow(text, low, high, step, format, decimals, this);
    connect(s, &SliderRow::valueEdited, this, function);
    body_->addWidget(s);
    return s;
  }
  PropertyList *facts() {
    auto *list = new PropertyList(this);
    body_->addWidget(list);
    return list;
  }

  AppController *app_;
  QVBoxLayout *body_;
};

class GridProperties : public DocumentProperties {
  Q_OBJECT
 public:
  GridProperties(AppController *app, GridViewModel *grid, QWidget *parent) : DocumentProperties(app, parent), grid_(grid) {
    TitleRow *row = title(grid->path());
    if (app->projectModel()->isOpen())
      row->addButton(QStringLiteral("folder-plus"), tr("Add to project"),
                     [this]() { app_->projectModel()->addGrid(grid_->path()); });
    colorMap_ = new Select(this);
    colorMap_->setObjectName(QStringLiteral("gridColorMap"));
    colorMap_->setItems(grid->colorMaps());
    body_->addWidget(labelled(tr("Colour table"), colorMap_, this));
    connect(colorMap_, &Select::activated, grid, &GridViewModel::setColorMap);
    auto_ = toggle(tr("Colour range from the data"), [this](bool on) { grid_->setAutoRange(on); });
    range_ = new QWidget(this);
    auto *rangeRow = new QHBoxLayout(range_);
    rangeRow->setContentsMargins(0, 0, 0, 0);
    rangeRow->setSpacing(6);
    low_ = new NumberEdit(false, range_);
    high_ = new NumberEdit(false, range_);
    rangeRow->addWidget(low_);
    rangeRow->addWidget(label(QStringLiteral("…"), "muted", range_));
    rangeRow->addWidget(high_);
    body_->addWidget(range_);
    connect(low_, &NumberEdit::valueEdited, grid, &GridViewModel::setRangeMin);
    connect(high_, &NumberEdit::valueEdited, grid, &GridViewModel::setRangeMax);
    shade_ = toggle(tr("Hillshade"), [this](bool on) { grid_->setHillshade(on); });
    shade_->setObjectName(QStringLiteral("gridHillshade"));
    azimuth_ = slider(tr("Light azimuth"), 0, 359, 1, QStringLiteral("%1°"), 0, [this](double v) { grid_->setAzimuth(v); });
    elevation_ = slider(tr("Light elevation"), 5, 90, 1, QStringLiteral("%1°"), 0, [this](double v) { grid_->setElevation(v); });
    exaggeration_ = slider(tr("Vertical exaggeration"), 0.5, 20, 0.5, QStringLiteral("×%1"), 1,
                           [this](double v) { grid_->setExaggeration(v); });
    heading(tr("Grid"));
    facts_ = facts();
    hint_ = paragraph(tr("Grid with quality grids (mbgrid -M) to see data counts, standard deviations and interpolated cells."),
                      "faint", this);
    body_->addWidget(hint_);
    connect(grid, &GridViewModel::stateChanged, this, &GridProperties::refresh);
    connect(grid, &GridViewModel::optionsChanged, this, &GridProperties::refresh);
    refresh();
  }

 private:
  void refresh() {
    const QVariantMap info = grid_->info(), stats = grid_->statistics();
    colorMap_->setCurrentIndex(grid_->colorMap());
    auto_->setChecked(grid_->autoRange());
    range_->setVisible(!grid_->autoRange());
    low_->setValue(grid_->rangeMin());
    high_->setValue(grid_->rangeMax());
    const bool shade = grid_->hillshade();
    shade_->setChecked(shade);
    azimuth_->setVisible(shade);
    elevation_->setVisible(shade);
    exaggeration_->setVisible(shade);
    azimuth_->setValue(grid_->azimuth());
    elevation_->setValue(grid_->elevation());
    exaggeration_->setValue(grid_->exaggeration());
    facts_->set(tr("Title"), get(info, "title").toString());
    facts_->set(tr("Size"), info.isEmpty() ? QString()
                                           : QStringLiteral("%1 × %2").arg(get(info, "nx").toInt()).arg(get(info, "ny").toInt()));
    facts_->set(tr("Coordinates"), get(info, "projectionName").toString());
    facts_->set(tr("Cell size"), info.isEmpty() ? QString()
                                                : formatNumber(get(info, "dx"), 6) + QStringLiteral(" / ") +
                                                      formatNumber(get(info, "dy"), 6), true);
    const auto name = [&info](const char *key, const char *fallback) {
      const QString n = get(info, key).toString();
      return n.isEmpty() ? QString::fromLatin1(fallback) : n;
    };
    facts_->set(name("xName", "x"), span(get(info, "xmin"), get(info, "xmax"), 6), true);
    facts_->set(name("yName", "y"), span(get(info, "ymin"), get(info, "ymax"), 6), true);
    facts_->set(QStringLiteral("z"), span(get(info, "zmin"), get(info, "zmax"), 2), true);
    facts_->set(tr("Mean ± σ"), stats.contains(QStringLiteral("mean"))
                                    ? formatNumber(get(stats, "mean"), 2) + QStringLiteral(" ± ") + formatNumber(get(stats, "stddev"), 2)
                                    : QString());
    facts_->set(tr("Empty cells"), stats.contains(QStringLiteral("emptyPercent"))
                                       ? formatNumber(get(stats, "emptyPercent"), 1) + QStringLiteral(" %") : QString());
    facts_->set(tr("Interpolated"), grid_->hasQualityGrids() ? formatNumber(grid_->interpolatedPercent(), 1) + QStringLiteral(" %")
                                                             : QString());
    hint_->setVisible(grid_->loaded() && !grid_->hasQualityGrids());
  }

  GridViewModel *grid_;
  Select *colorMap_;
  Switch *auto_, *shade_;
  QWidget *range_;
  NumberEdit *low_, *high_;
  SliderRow *azimuth_, *elevation_, *exaggeration_;
  PropertyList *facts_;
  QLabel *hint_;
};

class TerrainProperties : public DocumentProperties {
  Q_OBJECT
 public:
  TerrainProperties(AppController *app, TerrainViewModel *terrain, QWidget *parent)
      : DocumentProperties(app, parent), terrain_(terrain) {
    title(terrain->path());
    colorMap_ = new Select(this);
    colorMap_->setItems(terrain->colorMaps());
    body_->addWidget(labelled(tr("Colour table"), colorMap_, this));
    connect(colorMap_, &Select::activated, terrain, &TerrainViewModel::setColorMap);
    exaggeration_ = slider(tr("Vertical exaggeration"), 1, 50, 0.5, QStringLiteral("×%1"), 1,
                           [this](double v) { terrain_->setExaggeration(v); });
    depths_ = toggle(tr("Values are depths (positive down)"), [this](bool on) { terrain_->setDepthsPositive(on); });
    stipple_ = toggle(tr("Stipple interpolated cells"), [this](bool on) { terrain_->setShowInterpolated(on); });
    stipple_->setToolTip(tr("Cells without data are holes; stippled cells were filled by interpolation, they are not measured."));
    heading(tr("Measurement"));
    hint_ = paragraph(tr("Choose the measure or profile tool and click two points on the surface."), "faint", this);
    body_->addWidget(hint_);
    measurement_ = facts();
    profile_ = new TrackPlot(this);
    profile_->setObjectName(QStringLiteral("terrainProfile"));
    profile_->setGeographic(false);
    profile_->setXLabel(tr("distance (m)"));
    profile_->setFixedHeight(150);
    body_->addWidget(profile_);
    clear_ = new Button(tr("Clear the points"), Button::Outline, this);
    connect(clear_, &QAbstractButton::clicked, terrain, &TerrainViewModel::clearMarkers);
    body_->addLayout(buttonRow({clear_}));
    heading(tr("Grid"));
    facts_ = facts();
    connect(terrain, &TerrainViewModel::stateChanged, this, &TerrainProperties::refresh);
    connect(terrain, &TerrainViewModel::sceneChanged, this, &TerrainProperties::refresh);
    connect(terrain, &TerrainViewModel::markersChanged, this, &TerrainProperties::refreshMeasurement);
    refresh();
    refreshMeasurement();
  }

 private:
  static QString distance(const QVariant &metres) {
    if (!metres.isValid())
      return QString();
    const double m = metres.toDouble();
    return m >= 10000.0 ? formatNumber(m / 1000.0, 2) + QStringLiteral(" km") : formatNumber(m, 1) + QStringLiteral(" m");
  }

  void refresh() {
    const QVariantMap info = terrain_->info();
    colorMap_->setCurrentIndex(terrain_->colorMap());
    exaggeration_->setValue(terrain_->exaggeration());
    depths_->setChecked(terrain_->depthsPositive());
    stipple_->setVisible(terrain_->hasQualityGrids());
    stipple_->setChecked(terrain_->showInterpolated());
    facts_->set(tr("Size"), info.isEmpty() ? QString()
                                           : QStringLiteral("%1 × %2").arg(get(info, "nx").toInt()).arg(get(info, "ny").toInt()));
    facts_->set(tr("Extent"), info.isEmpty() ? QString()
                                             : formatNumber(get(info, "widthKm"), 2) + QStringLiteral(" × ") +
                                                   formatNumber(get(info, "heightKm"), 2) + QStringLiteral(" km"));
    facts_->set(tr("Coordinates"), get(info, "projection").toString());
  }

  void refreshMeasurement() {
    const QVariantMap m = terrain_->measurement();
    const QString units = get(terrain_->info(), "zUnits").toString();
    measurement_->set(tr("Horizontal"), distance(get(m, "horizontal")));
    measurement_->set(tr("Height difference"),
                      m.contains(QStringLiteral("dz"))
                          ? formatNumber(get(m, "dz"), 2) + QLatin1Char(' ') + (units.isEmpty() ? QStringLiteral("m") : units)
                          : QString());
    measurement_->set(tr("Slope distance"), distance(get(m, "slopeDistance")));
    measurement_->set(tr("Mean slope"), m.contains(QStringLiteral("slopeDegrees"))
                                            ? formatNumber(get(m, "slopeDegrees"), 2) + QStringLiteral("°") : QString());
    const QVariantList profile = terrain_->profile();
    profile_->setVisible(profile.size() > 1);
    profile_->setInvertY(terrain_->depthsPositive());
    profile_->setPoints(profile);
    hint_->setVisible(terrain_->markerCount() < 2);
    measurement_->setVisible(terrain_->markerCount() >= 2);
    clear_->setVisible(terrain_->markerCount() > 0);
  }

  TerrainViewModel *terrain_;
  Select *colorMap_;
  SliderRow *exaggeration_;
  Switch *depths_, *stipple_;
  QLabel *hint_;
  PropertyList *measurement_, *facts_;
  TrackPlot *profile_;
  Button *clear_;
};

class Swatch : public QWidget {
 public:
  Swatch(const QColor &color, QWidget *parent) : QWidget(parent), color_(color) { setFixedSize(10, 10); }

 protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(color_);
    p.drawRoundedRect(rect(), 2.5, 2.5);
  }

 private:
  QColor color_;
};

class EditorProperties : public DocumentProperties {
  Q_OBJECT
 public:
  EditorProperties(AppController *app, SoundingEditorModel *editor, QWidget *parent)
      : DocumentProperties(app, parent), editor_(editor) {
    auto *row = new TitleRow(this);
    row->setTitle(tr("Sounding editor"));
    row->setToolTip(tr("Edits are kept in the edit save files of the lines (as with mbedit and mbeditviz) and applied when "
                       "the lines are processed; the data files are not changed."));
    discard_ = row->addButton(QStringLiteral("rotate-ccw"), tr("Discard the unsaved edits"), [this]() { editor_->revert(); });
    reload_ = row->addButton(QStringLiteral("refresh-cw"), tr("Reload"), [this]() { editor_->reload(); });
    body_->addWidget(row);
    warning_ = paragraph(QString(), "warning", this);
    body_->addWidget(warning_);
    lines_ = new QVBoxLayout;
    lines_->setSpacing(4);
    body_->addLayout(lines_);
    colorMode_ = new Select(this);
    colorMode_->setItems({tr("Depth"), tr("Survey line"), tr("Flag state"), tr("Beam number")});
    body_->addWidget(labelled(tr("Colour by"), colorMode_, this));
    connect(colorMode_, &Select::activated, editor, &SoundingEditorModel::setColorMode);
    flagged_ = toggle(tr("Show flagged soundings"), [this](bool on) { editor_->setShowFlagged(on); });
    pointSize_ = slider(tr("Point size"), 1, 8, 1, QStringLiteral("%1"), 0,
                        [this](double v) { editor_->setPointSize(static_cast<int>(v)); });
    exaggeration_ = slider(tr("Vertical exaggeration"), 1, 50, 0.5, QStringLiteral("×%1"), 1,
                           [this](double v) { editor_->setExaggeration(v); });
    heading(tr("Soundings"));
    counts_ = facts();
    process_ = new Button(tr("Process these lines…"), Button::Outline, this);
    connect(process_, &QAbstractButton::clicked, this, [this]() {
      app_->projectModel()->selectIds(editor_->lineIds());
      app_->trigger(QStringLiteral("ui:panel:process"));
    });
    body_->addLayout(buttonRow({process_}));
    heading(tr("Sounding under the cursor"));
    hint_ = paragraph(tr("Point at a sounding to see its line, ping and beam."), "faint", this);
    body_->addWidget(hint_);
    probe_ = facts();
    connect(editor, &SoundingEditorModel::stateChanged, this, &EditorProperties::refresh);
    connect(editor, &SoundingEditorModel::countsChanged, this, &EditorProperties::refreshCounts);
    connect(editor, &SoundingEditorModel::selectionChanged, this, &EditorProperties::refreshCounts);
    connect(editor, &SoundingEditorModel::probeChanged, this, &EditorProperties::refreshProbe);
    refresh();
    refreshProbe();
  }

 private:
  void refresh() {
    warning_->setText(editor_->warning());
    warning_->setVisible(!editor_->warning().isEmpty());
    if (editor_->lines() != shownLines_) {
      shownLines_ = editor_->lines();
      clearLayout(lines_);
      for (const QVariant &v : shownLines_) {
        const QVariantMap line = v.toMap();
        auto *box = new QWidget(this);
        auto *row = new QHBoxLayout(box);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        row->addWidget(new Swatch(get(line, "color").value<QColor>(), box));
        auto *name = new ElidedLabel(get(line, "name").toString(), box);
        name->setMode(Qt::ElideMiddle);
        row->addWidget(name, 1);
        row->addWidget(label(tr("%1 pings").arg(get(line, "pings").toInt()), "faint", box));
        lines_->addWidget(box);
      }
    }
    colorMode_->setCurrentIndex(editor_->colorMode());
    flagged_->setChecked(editor_->showFlagged());
    pointSize_->setValue(editor_->pointSize());
    exaggeration_->setValue(editor_->exaggeration());
    refreshCounts();
  }

  void refreshCounts() {
    const QLocale locale;
    const int edits = editor_->editCount();
    counts_->set(tr("Total"), locale.toString(static_cast<qlonglong>(editor_->soundingCount())));
    counts_->set(tr("Flagged"), locale.toString(static_cast<qlonglong>(editor_->flaggedCount())));
    counts_->set(tr("Selected"), locale.toString(static_cast<qlonglong>(editor_->selectedCount())));
    counts_->set(tr("Unsaved edits"), locale.toString(static_cast<qlonglong>(edits)));
    counts_->set(tr("Depth"), editor_->loaded() ? span(editor_->depthMin(), editor_->depthMax(), 1, QStringLiteral("m")) : QString());
    discard_->setEnabled(edits > 0);
    reload_->setEnabled(!editor_->busy());
    process_->setEnabled(edits == 0 && editor_->loaded());
    process_->setToolTip(edits > 0 ? tr("Save the edits first") : QString());
  }

  void refreshProbe() {
    const QVariantMap p = editor_->probe();
    const bool any = p.contains(QStringLiteral("index"));
    hint_->setVisible(!any);
    probe_->setVisible(any);
    if (!any)
      return;
    const int multiplicity = get(p, "multiplicity").toInt();
    probe_->set(tr("Survey line"), get(p, "line").toString());
    probe_->set(tr("Ping"), get(p, "ping").toString() +
                                (multiplicity > 0 ? QStringLiteral(" (%1)").arg(tr("multiplicity %1").arg(multiplicity)) : QString()));
    probe_->set(tr("Time"), get(p, "time").toString(), true);
    probe_->set(tr("Beam"), get(p, "beam").toString());
    probe_->set(tr("Depth"), formatNumber(get(p, "depth"), 2) + QStringLiteral(" m"));
    probe_->set(tr("Position"), formatNumber(get(p, "lon"), 6) + QStringLiteral("  ") + formatNumber(get(p, "lat"), 6), true);
    probe_->set(tr("State"), get(p, "flag").toString() + (get(p, "edited").toBool() ? QStringLiteral(" · ") + tr("edited") : QString()));
  }

  SoundingEditorModel *editor_;
  IconButton *discard_, *reload_;
  QLabel *warning_, *hint_;
  QVBoxLayout *lines_;
  QVariantList shownLines_;
  Select *colorMode_;
  Switch *flagged_;
  SliderRow *pointSize_, *exaggeration_;
  PropertyList *counts_, *probe_;
  Button *process_;
};

class InspectProperties : public DocumentProperties {
  Q_OBJECT
 public:
  InspectProperties(AppController *app, SwathViewModel *swath, QWidget *parent)
      : DocumentProperties(app, parent), swath_(swath) {
    title_ = new TitleRow(this);
    title_->addButton(QStringLiteral("square-terminal"), tr("Statistics with mbinfo"),
                      [this]() { app_->runToolOn(QStringLiteral("mbinfo"), swath_->path()); });
    title_->addButton(QStringLiteral("folder-open"), tr("Show in folder"), [this]() { app_->showInFolder(swath_->path()); });
    body_->addWidget(title_);
    version_ = new Select(this);
    version_->setObjectName(QStringLiteral("versionSelect"));
    version_->setToolTip(tr("Statistics and depths are those of the version shown. Edits and corrections appear in the "
                            "processed file after processing."));
    versionRow_ = labelled(tr("Version"), version_, this);
    body_->addWidget(versionRow_);
    connect(version_, &Select::activated, this, [this](int index) {
      if (index >= 0 && index < versions_.size())
        swath_->setVersion(versions_[index]);
    });
    edit_ = new Button(tr("Edit the soundings"), Button::Outline, this);
    connect(edit_, &QAbstractButton::clicked, this, [this]() { app_->openEditor({swath_->lineId()}); });
    body_->addLayout(buttonRow({edit_}));
    heading(tr("Details"));
    facts_ = facts();
    connect(swath, &SwathViewModel::stateChanged, this, &InspectProperties::refresh);
    connect(swath, &SwathViewModel::versionChanged, this, &InspectProperties::refresh);
    refresh();
  }

 private:
  static QString versionName(const QString &version) {
    if (version == QLatin1String("original"))
      return tr("Original (raw) file");
    if (version == QLatin1String("preprocessed"))
      return tr("Preprocessed file");
    if (version == QLatin1String("processed"))
      return tr("Processed file (mbprocess)");
    return version;
  }

  void refresh() {
    title_->setTitle(swath_->fileName());
    versions_.clear();
    QStringList names;
    for (const QVariant &v : swath_->versions()) {
      const QVariantMap version = v.toMap();
      if (!get(version, "exists").toBool())
        continue;
      versions_ << get(version, "version").toString();
      names << versionName(versions_.back());
    }
    version_->setItems(names);
    version_->setCurrentIndex(static_cast<int>(versions_.indexOf(swath_->version())));
    versionRow_->setVisible(!versions_.isEmpty());
    edit_->setVisible(!swath_->lineId().isEmpty());
    const QVariantMap s = swath_->loaded() ? swath_->summary() : QVariantMap();
    const QLocale locale;
    facts_->set(tr("Format"), s.isEmpty() ? QString()
                                          : QStringLiteral("%1 (%2)").arg(get(s, "formatName").toString(), get(s, "format").toString()));
    facts_->set(tr("Start"), get(s, "timeStart").toString());
    facts_->set(tr("End"), get(s, "timeEnd").toString());
    facts_->set(tr("Longitude"), span(get(s, "lonMin"), get(s, "lonMax"), 6), true);
    facts_->set(tr("Latitude"), span(get(s, "latMin"), get(s, "latMax"), 6), true);
    facts_->set(tr("Depth"), span(get(s, "depthMin"), get(s, "depthMax"), 2, QStringLiteral("m")));
    facts_->set(tr("Beams per ping"), get(s, "maxBeams").toString());
    facts_->set(tr("Beams"), s.isEmpty() ? QString()
                                         : tr("%1 total, %2 good, %3 flagged")
                                               .arg(locale.toString(get(s, "beamsTotal").toLongLong()),
                                                    locale.toString(get(s, "beamsGood").toLongLong()),
                                                    locale.toString(get(s, "beamsFlagged").toLongLong())));
    facts_->set(tr("File"), swath_->path(), true);
  }

  SwathViewModel *swath_;
  TitleRow *title_;
  Select *version_;
  QWidget *versionRow_;
  QStringList versions_;
  Button *edit_;
  PropertyList *facts_;
};

// ---------------------------------------------------------------------------

Inspector::Inspector(AppController *app, QWidget *parent) : QWidget(parent), app_(app) {
  setRegion(this, "chrome");
  setMinimumWidth(260);
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  stack_ = new QStackedWidget(this);
  layout->addWidget(stack_);
  properties_ = new ScrollPanel(stack_);
  properties_->setObjectName(QStringLiteral("propertiesPanel"));
  properties_->body()->setContentsMargins(16, 6, 6, 16);
  form_ = new ProcessingForm(app, stack_);
  form_->setObjectName(QStringLiteral("processingPanel"));
  stack_->addWidget(properties_);
  stack_->addWidget(form_);
  connect(form_, &ProcessingForm::closeRequested, this, &Inspector::panelClosed);

  const ProjectViewModel *project = app->projectModel();
  connect(project, &ProjectViewModel::projectChanged, this, &Inspector::schedule);
  connect(project, &ProjectViewModel::linesChanged, this, &Inspector::schedule);
  connect(project, &ProjectViewModel::selectionChanged, this, [this]() {
    picked_ = true;
    schedule();
  });
  connect(project, &ProjectViewModel::mapChanged, this, &Inspector::schedule);
  connect(app->workspaceModel(), &WorkspaceModel::currentChanged, this, [this]() {
    picked_ = false;  // the document counts again
    schedule();
  });
  rebuild();
}

void Inspector::setPanel(const QString &kind) {
  panel_ = kind;
  stack_->setCurrentIndex(kind.isEmpty() ? 0 : 1);
  emit contentChanged();
}

void Inspector::setProduct(const QString &assetId) {
  picked_ = !assetId.isEmpty();
  product_ = assetId;
  rebuild();
}

bool Inspector::hasContent() const { return !panel_.isEmpty() || properties_->body()->count() > 1; }

void Inspector::schedule() {
  // a project change emits several signals
  if (scheduled_)
    return;
  scheduled_ = true;
  QTimer::singleShot(0, this, &Inspector::rebuild);
}

void Inspector::rebuild() {
  scheduled_ = false;
  QVBoxLayout *body = properties_->body();
  const WorkspaceModel *workspaces = app_->workspaceModel();
  const ProjectViewModel *project = app_->projectModel();

  // the widget of the active document stays while the document stays
  QObject *document = workspaces->currentDocument();
  const QString workspace = workspaces->currentWorkspace();
  const QString argument = workspaces->currentArgument();
  if (documentWidget_ != nullptr)
    body->removeWidget(documentWidget_);
  if (document != document_ || argument != documentArgument_) {
    delete documentWidget_.data();
    document_ = document;
    documentArgument_ = argument;
    QWidget *in = properties_->widget();
    if (auto *grid = qobject_cast<GridViewModel *>(document))
      documentWidget_ = new GridProperties(app_, grid, in);
    else if (auto *terrain = qobject_cast<TerrainViewModel *>(document))
      documentWidget_ = new TerrainProperties(app_, terrain, in);
    else if (auto *editor = qobject_cast<SoundingEditorModel *>(document))
      documentWidget_ = new EditorProperties(app_, editor, in);
    else if (auto *swath = qobject_cast<SwathViewModel *>(document))
      documentWidget_ = new InspectProperties(app_, swath, in);
  }
  clearLayout(body);
  if (documentWidget_ != nullptr) {
    body->addWidget(documentWidget_);
    documentWidget_->show();
  }

  if (project->isOpen()) {
    const auto divide = [this, body]() {
      if (body->count() == 0)
        return;
      body->addSpacing(6);
      body->addWidget(separator(Qt::Horizontal, properties_->widget()));
      body->addSpacing(2);
    };
    // the figure of the active document is described like a selected product
    const QString figure = workspace == QLatin1String("figure") ? argument : QString();
    // on the map the selection; beside other documents only what is picked
    // in the sidebar while they are shown
    const bool picked = picked_ || workspace == QLatin1String("map");
    const QString product = picked && !product_.isEmpty() ? product_ : figure;
    const bool own = documentWidget_ != nullptr && !product.isEmpty() && project->productPath(product) == argument;
    const bool showProduct = !product.isEmpty() && !own && !project->productInfo(product).isEmpty();
    if (showProduct) {
      divide();
      const QString kept = product_;
      product_ = product;
      addProduct(body);
      product_ = kept;
    } else if (picked && project->selectedCount() == 1) {
      const auto *swath = qobject_cast<SwathViewModel *>(document);
      if (swath == nullptr || swath->lineId() != project->selectedIds().value(0)) {
        divide();
        addLine(body);
      }
    } else if (picked && documentWidget_ == nullptr) {
      addProject(body);
    }
  }
  body->addStretch(1);
  emit contentChanged();
}

void Inspector::addProduct(QVBoxLayout *body) {
  QWidget *in = properties_->widget();
  ProjectViewModel *project = app_->projectModel();
  const QString id = product_;
  const QVariantMap info = project->productInfo(id);
  const QString path = project->productPath(id);
  const QString type = get(info, "type").toString();
  const QString status = get(info, "status").toString();
  const bool mappable = get(info, "mappable").toBool();
  const bool openable = mappable || type == QLatin1String("figure");
  const bool regenerable = get(info, "regenerable").toBool();
  const qint64 job = get(info, "job").toLongLong();

  auto *title = new TitleRow(in);
  title->setTitle(get(info, "label").toString());
  if (regenerable)
    title->addButton(QStringLiteral("refresh-cw"), tr("Make again with the current data"),
                     [project, id]() { project->regenerateProduct(id); });
  if (type == QLatin1String("figure") && !path.isEmpty())
    title->addButton(QStringLiteral("external-link"), tr("Open the file"), [this, path]() { app_->openPath(path); });
  title->addButton(QStringLiteral("folder-open"), tr("Show in folder"), [this, path]() { app_->showInFolder(path); });
  body->addWidget(title);

  if (status == QLatin1String("outdated") || status == QLatin1String("pending")) {
    const int stale = get(info, "staleInputs").toInt();
    body->addWidget(paragraph(status == QLatin1String("outdated")
                                  ? tr("Outdated: %1 of its survey lines changed since it was made.").arg(stale)
                                  : tr("%1 of its survey lines have edits or corrections that are not processed yet.").arg(stale),
                              "warning", in));
  }
  auto *actions = new QHBoxLayout;
  actions->setSpacing(6);
  const auto action = [this, in, actions](const QString &text, std::function<void()> function) {
    auto *b = new Button(text, Button::Outline, in);
    connect(b, &QAbstractButton::clicked, this, [function = std::move(function)]() { function(); });
    actions->addWidget(b);
  };
  const bool shown = app_->workspaceModel()->currentArgument() == id;
  if (openable && !shown)
    action(tr("Open"), [this, id, path, mappable]() { mappable ? app_->openGrid(path) : app_->openFigure(id); });
  if (mappable) {
    action(tr("3D"), [this, path]() { app_->openTerrain(path); });
    action(tr("Export…"), [this, id]() {
      app_->processingModel()->setKind(QStringLiteral("export"));
      app_->processingModel()->setValue(QStringLiteral("source"), id);
      emit panelRequested(QStringLiteral("export"));
    });
  } else if (job > 0) {
    action(tr("Change settings…"), [this, job]() {
      if (app_->processingModel()->loadRequest(job))
        emit panelRequested(app_->processingModel()->kind());
    });
  }
  actions->addStretch(1);
  body->addLayout(actions);

  if (mappable) {
    body->addSpacing(8);
    body->addWidget(label(tr("Map layer"), "strong", in));
    auto *visible = new Switch(tr("Show on the map"), in);
    visible->setObjectName(QStringLiteral("layerVisible"));
    visible->setChecked(get(info, "layer").toBool() && get(info, "visible").toBool());
    connect(visible, &QAbstractButton::clicked, this, [project, id](bool on) { project->setLayerVisible(id, on); });
    body->addWidget(visible);
    auto *opacity = new SliderRow(tr("Opacity"), 0, 100, 5, QStringLiteral("%1 %"), 0, in);
    opacity->setValue(info.value(QStringLiteral("opacity"), 1.0).toDouble() * 100.0);
    connect(opacity, &SliderRow::released, this, [project, id](double v) { project->setLayerOpacity(id, v / 100.0); });
    body->addWidget(opacity);
    auto *shade = new Switch(tr("Hillshade"), in);
    shade->setChecked(get(info, "hillshade").toBool());
    connect(shade, &QAbstractButton::clicked, this, [project, id](bool on) { project->setLayerHillshade(id, on); });
    body->addWidget(shade);
    auto *colors = new Select(in);
    colors->setItems(app_->colorMaps());
    colors->setCurrentIndex(get(info, "colorMap").toInt());
    connect(colors, &Select::activated, this, [project, id](int index) { project->setLayerColorMap(id, index); });
    body->addWidget(labelled(tr("Colour table"), colors, in));
  }
  body->addSpacing(8);
  body->addWidget(label(tr("Details"), "strong", in));
  auto *facts = new PropertyList(in);
  facts->set(tr("File"), get(info, "fileName").toString(), true);
  facts->set(tr("Made"), get(info, "created").toString());
  // what it was made with, in the words of the form
  const QString kind = type.startsWith(QLatin1String("mosaic"))   ? QStringLiteral("mosaic")
                       : type.startsWith(QLatin1String("grid"))   ? QStringLiteral("grid")
                       : type.startsWith(QLatin1String("figure")) ? QStringLiteral("figure")
                                                                  : QStringLiteral("export");
  for (const auto &fact : app_->processingModel()->describe(kind, get(info, "parameters").toMap()))
    facts->set(fact.first, fact.second);
  body->addWidget(facts);
}

void Inspector::addLine(QVBoxLayout *body) {
  QWidget *in = properties_->widget();
  const QVariantMap line = app_->projectModel()->lineInfo(app_->projectModel()->selectedIds().value(0));
  const QString id = get(line, "lineId").toString(), path = get(line, "path").toString();
  if (id.isEmpty())
    return;
  auto *title = new TitleRow(in);
  title->setTitle(get(line, "name").toString());
  title->addButton(QStringLiteral("square-terminal"), tr("Statistics with mbinfo"),
                   [this, path]() { app_->runToolOn(QStringLiteral("mbinfo"), path); });
  title->addButton(QStringLiteral("folder-open"), tr("Show in folder"), [this, path]() { app_->showInFolder(path); });
  body->addWidget(title);
  auto *inspect = new Button(tr("Inspect"), Button::Outline, in);
  auto *edit = new Button(tr("Edit the soundings"), Button::Outline, in);
  connect(inspect, &QAbstractButton::clicked, this, [this, id]() { app_->inspectLine(id); });
  connect(edit, &QAbstractButton::clicked, this, [this, id]() { app_->openEditor({id}); });
  body->addLayout(buttonRow({inspect, edit}));
  const QString status = get(line, "status").toString();
  auto *facts = new PropertyList(in);
  facts->set(tr("State"), status == QLatin1String("processed")             ? tr("processed (up to date)")
                          : status == QLatin1String("edits-pending")       ? tr("edits not processed yet")
                          : status == QLatin1String("corrections-pending") ? tr("corrections not processed yet")
                          : status == QLatin1String("processing-required") ? tr("edits or corrections set, not processed yet")
                                                                           : tr("unprocessed"));
  facts->set(tr("Format"), QStringLiteral("%1 (%2)").arg(get(line, "formatName").toString(), get(line, "format").toString()));
  facts->set(tr("Start"), get(line, "timeStart").toString());
  facts->set(tr("End"), get(line, "timeEnd").toString());
  if (get(line, "inspected").toBool()) {
    facts->set(tr("Pings"), get(line, "records").toString());
    facts->set(tr("Track length"), formatNumber(get(line, "trackKm"), 2) + QStringLiteral(" km"));
    facts->set(tr("Depth"), span(get(line, "depthMin"), get(line, "depthMax"), 1, QStringLiteral("m")));
  }
  facts->set(tr("Size"), formatNumber(get(line, "sizeMB"), 1) + QStringLiteral(" MB"));
  facts->set(tr("File"), path, true);
  body->addSpacing(4);
  body->addWidget(facts);
}

void Inspector::addProject(QVBoxLayout *body) {
  const ProjectViewModel *project = app_->projectModel();
  const QVariantMap s = project->summary();
  if (get(s, "lines").toInt() == 0)
    return;
  QWidget *in = properties_->widget();
  auto *title = new TitleRow(in);
  title->setTitle(project->selectedCount() > 1 ? project->selectionText() : project->name());
  body->addWidget(title);
  auto *facts = new PropertyList(in);
  facts->set(tr("Survey lines"), get(s, "lines").toString());
  facts->set(tr("Track length"), formatNumber(get(s, "trackKm"), 1) + QStringLiteral(" km"));
  facts->set(tr("Depth"), get(s, "hasDepth").toBool() ? span(get(s, "depthMin"), get(s, "depthMax"), 0, QStringLiteral("m")) : QString());
  facts->set(tr("Start"), get(s, "timeStart").toString());
  facts->set(tr("End"), get(s, "timeEnd").toString());
  facts->set(tr("Formats"), get(s, "formats").toString());
  facts->set(tr("Data"), formatNumber(get(s, "sizeMB"), 1) + QStringLiteral(" MB"));
  if (get(s, "hasBounds").toBool()) {
    facts->set(tr("Longitude"), span(get(s, "west"), get(s, "east"), 4), true);
    facts->set(tr("Latitude"), span(get(s, "south"), get(s, "north"), 4), true);
  }
  facts->set(tr("Folder"), project->root(), true);
  body->addWidget(facts);
}

}  // namespace mbstudio::ui

#include "Inspector.moc"
