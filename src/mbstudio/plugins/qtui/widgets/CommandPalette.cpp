#include "CommandPalette.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QSet>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

#include "Controls.h"
#include "ListView.h"
#include "Theme.h"
#include "viewmodels/AppController.h"
#include "viewmodels/ProjectViewModel.h"
#include "viewmodels/ToolsViewModel.h"
#include "viewmodels/VariantListModel.h"
#include "viewmodels/WorkspaceModel.h"

namespace mbstudio::ui {

namespace {
constexpr int kShadow = 18;
constexpr int kSearch = 42;  // height of the search field
constexpr int kLimit = 80;  // rows of one search
}  // namespace

CommandPalette::CommandPalette(AppController *app, QWidget *window) : QWidget(window), app_(app) {
  setObjectName(QStringLiteral("commandPalette"));
  hide();
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(kShadow + 1, kShadow + 1, kShadow + 1, kShadow + 6);
  layout->setSpacing(0);
  search_ = new SearchEdit(tr("Search actions, survey lines, products and programs"), this);
  search_->setObjectName(QStringLiteral("paletteSearch"));
  search_->setProperty("flat", true);
  search_->setFixedHeight(kSearch);
  layout->addWidget(search_);
  layout->addWidget(separator(Qt::Horizontal, this));
  model_ = new QStandardItemModel(this);
  list_ = new ListView(this);
  list_->setObjectName(QStringLiteral("paletteList"));
  list_->setFocusPolicy(Qt::NoFocus);
  list_->setPlaceholder(tr("Nothing found."));
  list_->setRowFunction([this](const QModelIndex &i) {
    Row row;
    if (i.row() >= shown_.size())
      return row;
    const Entry &e = entries_[shown_[i.row()]];
    row.section = e.section;
    row.icon = e.icon;
    row.title = e.title;
    row.trailing = e.detail;
    row.selected = i.row() == current_;
    return row;
  });
  list_->setModel(model_);
  layout->addWidget(list_, 1);
  connect(search_->edit(), &QLineEdit::textChanged, this, &CommandPalette::filter);
  connect(list_, &ListView::picked, this, [this](const QModelIndex &i) { run(i.row()); });
  search_->edit()->installEventFilter(this);
  window->installEventFilter(this);
}

void CommandPalette::place() {
  const QWidget *window = parentWidget();
  const int width = std::min(620, window->width() - 40) + 2 * kShadow;
  // as high as its results, up to a limit
  const int rows = std::max(list_->contentHeight(), 40) + kSearch + 10 + 2 * kShadow;
  const int height = std::min({rows, 440 + 2 * kShadow, window->height() - 100 + 2 * kShadow});
  setGeometry((window->width() - width) / 2, 40 - kShadow, width, height);
}

void CommandPalette::open() {
  if (isVisible()) {
    hide();
    return;
  }
  rebuild();
  search_->edit()->clear();
  filter();
  place();
  show();
  raise();
  search_->edit()->setFocus();
}

void CommandPalette::rebuild() {
  entries_.clear();
  QSet<QString> commands;
  const auto trigger = [this](const QString &command) { return [this, command]() { app_->trigger(command); }; };
  // actions, in the order of the menus
  static const QStringList menus = {QStringLiteral("file"),     QStringLiteral("data"),   QStringLiteral("process"),
                                    QStringLiteral("analysis"), QStringLiteral("edit"),   QStringLiteral("view"),
                                    QStringLiteral("window"),   QStringLiteral("help")};
  const QVariantList actions = app_->actions();
  for (const QString &menu : menus)
    for (const QVariant &v : actions) {
      const QVariantMap a = v.toMap();
      const QString command = a.value(QStringLiteral("command")).toString();
      if (a.value(QStringLiteral("menu")).toString() != menu || command == QLatin1String("ui:palette"))
        continue;
      commands.insert(command);
      if (usable_ && !usable_(command))
        continue;
      Entry e;
      e.section = tr("Actions");
      e.icon = icons::resolve(a.value(QStringLiteral("icon")).toString());
      e.title = a.value(QStringLiteral("title")).toString().remove(QStringLiteral("…"));
      e.detail = QKeySequence(a.value(QStringLiteral("shortcut")).toString()).toString(QKeySequence::NativeText);
      e.search = e.title;
      e.always = true;
      e.run = trigger(command);
      entries_.push_back(e);
    }
  // views of plugins that have no action of their own
  for (const QVariant &v : app_->workspaceModel()->available()) {
    const QVariantMap w = v.toMap();
    const QString command = QStringLiteral("ui:workspace:") + w.value(QStringLiteral("id")).toString();
    if (commands.contains(command) || !w.value(QStringLiteral("singleton")).toBool())
      continue;
    Entry e;
    e.section = tr("Actions");
    e.icon = icons::resolve(w.value(QStringLiteral("icon")).toString());
    e.title = w.value(QStringLiteral("title")).toString();
    e.search = e.title;
    e.always = true;
    e.run = trigger(command);
    entries_.push_back(e);
  }
  ProjectViewModel *project = app_->projectModel();
  if (project->isOpen()) {
    for (const QVariantMap &l : qobject_cast<VariantListModel *>(project->lines())->items()) {
      const QString id = l.value(QStringLiteral("lineId")).toString();
      Entry e;
      e.section = tr("Survey lines");
      e.icon = QStringLiteral("waves");
      e.title = l.value(QStringLiteral("name")).toString();
      e.detail = l.value(QStringLiteral("formatName")).toString();
      e.search = e.title;
      e.run = [this, project, id]() {
        project->select(id, 0);
        app_->inspectLine(id);
      };
      entries_.push_back(e);
    }
    for (const QVariantMap &p : qobject_cast<VariantListModel *>(project->products())->items()) {
      const QString id = p.value(QStringLiteral("assetId")).toString();
      const bool mappable = p.value(QStringLiteral("mappable")).toBool();
      const bool figure = p.value(QStringLiteral("type")).toString() == QLatin1String("figure");
      Entry e;
      e.section = tr("Products");
      e.icon = figure ? QStringLiteral("image") : mappable ? QStringLiteral("mountain") : QStringLiteral("file-output");
      e.title = p.value(QStringLiteral("label")).toString();
      e.detail = p.value(QStringLiteral("fileName")).toString();
      e.search = e.title + QLatin1Char(' ') + e.detail;
      e.run = [this, project, id, mappable, figure]() {
        if (mappable)
          app_->openGrid(project->productPath(id));
        else if (figure)
          app_->openFigure(id);
        emit productChosen(id);
      };
      entries_.push_back(e);
    }
  }
  for (const QVariant &v : app_->toolsModel()->programs()) {
    const QVariantMap t = v.toMap();
    const QString name = t.value(QStringLiteral("name")).toString();
    Entry e;
    e.section = tr("Programs");
    e.icon = QStringLiteral("square-terminal");
    e.title = name;
    e.detail = t.value(QStringLiteral("summary")).toString();
    e.search = e.title + QLatin1Char(' ') + e.detail;
    e.run = [this, name]() {
      app_->toolsModel()->selectTool(name);
      app_->openWorkspace(QStringLiteral("programs"));
    };
    entries_.push_back(e);
  }
  for (const QVariant &v : app_->commands()) {
    const QVariantMap c = v.toMap();
    Entry e;
    e.section = tr("Commands");
    e.icon = QStringLiteral("cpu");
    e.title = c.value(QStringLiteral("id")).toString();
    e.detail = c.value(QStringLiteral("description")).toString();
    e.search = e.title + QLatin1Char(' ') + e.detail;
    e.run = trigger(e.title);
    entries_.push_back(e);
  }
}

void CommandPalette::filter() {
  const QStringList words = search_->edit()->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
  shown_.clear();
  for (int i = 0; i < entries_.size() && shown_.size() < kLimit; i++) {
    const Entry &e = entries_[i];
    const bool all = std::all_of(words.begin(), words.end(),
                                 [&e](const QString &w) { return e.search.contains(w, Qt::CaseInsensitive); });
    if (words.isEmpty() ? e.always : all)
      shown_ << i;
  }
  current_ = 0;
  model_->clear();
  for (int i = 0; i < shown_.size(); i++)
    model_->appendRow(new QStandardItem);
  list_->scrollToTop();
  place();
}

void CommandPalette::move(int step) {
  if (shown_.isEmpty())
    return;
  current_ = (current_ + step + static_cast<int>(shown_.size())) % static_cast<int>(shown_.size());
  list_->scrollTo(model_->index(current_, 0));
  list_->viewport()->update();
}

void CommandPalette::run(int row) {
  if (row < 0 || row >= shown_.size())
    return;
  const auto function = entries_[shown_[row]].run;
  hide();
  parentWidget()->setFocus();
  // not from within the event of the palette: the action may open a dialog
  if (function)
    QTimer::singleShot(0, this, function);
}

bool CommandPalette::eventFilter(QObject *object, QEvent *event) {
  if (object == parentWidget()) {
    if (event->type() == QEvent::Resize && isVisible())
      place();
    return QWidget::eventFilter(object, event);
  }
  if (event->type() == QEvent::FocusOut) {
    if (static_cast<QFocusEvent *>(event)->reason() != Qt::PopupFocusReason && !isAncestorOf(QApplication::focusWidget()))
      hide();
  } else if (event->type() == QEvent::KeyPress) {
    switch (static_cast<QKeyEvent *>(event)->key()) {
      case Qt::Key_Down: move(1); return true;
      case Qt::Key_Up: move(-1); return true;
      case Qt::Key_PageDown: move(std::min<int>(8, shown_.size() - 1 - current_)); return true;
      case Qt::Key_PageUp: move(-std::min(8, current_)); return true;
      case Qt::Key_Return:
      case Qt::Key_Enter: run(current_); return true;
      case Qt::Key_Escape:
        hide();
        parentWidget()->setFocus();
        return true;
      case Qt::Key_Tab: return true;
      default: break;
    }
  }
  return QWidget::eventFilter(object, event);
}

void CommandPalette::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  const QRectF card = QRectF(rect()).adjusted(kShadow, kShadow, -kShadow, -kShadow);
  // a soft shadow: it floats above the documents
  p.setPen(Qt::NoPen);
  for (int i = kShadow; i > 0; i -= 2) {
    p.setBrush(QColor(0, 0, 0, c.dark ? 11 : 5));
    p.drawRoundedRect(card.adjusted(-i, -i + 5, i, i), 10 + i, 10 + i);
  }
  p.setPen(c.borderStrong);
  p.setBrush(c.popover);
  p.drawRoundedRect(card.adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
}

}  // namespace mbstudio::ui
