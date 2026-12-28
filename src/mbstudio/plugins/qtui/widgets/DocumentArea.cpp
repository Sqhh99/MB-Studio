#include "DocumentArea.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QSet>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>

#include "Controls.h"
#include "Pages.h"
#include "Theme.h"
#include "viewmodels/AppController.h"
#include "viewmodels/SoundingEditorModel.h"
#include "viewmodels/WorkspaceModel.h"

namespace mbstudio::ui {

namespace {
constexpr int kWidest = 220;
constexpr int kNarrowest = 100;
}  // namespace

TabStrip::TabStrip(AppController *app, int group, QWidget *parent)
    : QWidget(parent), app_(app), model_(app->workspaceModel()), group_(group) {
  setMouseTracking(true);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  connect(app, &AppController::unsavedEditsChanged, this, qOverload<>(&QWidget::update));
  refresh();
}

void TabStrip::refresh() {
  tabs_.clear();
  for (int i = 0; i < model_->count(); i++) {
    const QModelIndex index = model_->index(i);
    if (model_->group(i) != group_)
      continue;
    tabs_.push_back({i, index.data(WorkspaceModel::TitleRole).toString(), index.data(WorkspaceModel::IconRole).toString(),
                     QRect(), index.data(WorkspaceModel::ShownRole).toBool(), i == model_->currentIndex()});
  }
  layoutTabs();
  // bring the shown tab into view
  for (const Tab &t : tabs_)
    if (t.shown) {
      if (t.rect.left() < 0)
        offset_ += t.rect.left();
      else if (t.rect.right() > width())
        offset_ += t.rect.right() - width() + 4;
    }
  layoutTabs();
  update();
}

void TabStrip::layoutTabs() {
  const QFontMetrics fm(Theme::font(13));
  QVector<int> widths;
  int total = 8;
  for (const Tab &t : tabs_) {
    widths << std::min(kWidest, fm.horizontalAdvance(t.title) + 58);
    total += widths.back() + 2;
  }
  // tabs become narrower before they scroll
  if (total > width() && !tabs_.isEmpty()) {
    // the widest ones first, so that short titles stay readable
    QVector<int> sorted = widths;
    std::sort(sorted.begin(), sorted.end());
    int room = width() - 8, left = static_cast<int>(sorted.size()), widest = kWidest;
    for (const int w : sorted) {
      widest = room / left - 2;
      if (w >= widest)
        break;
      room -= w + 2;
      left--;
    }
    widest = std::max(kNarrowest, widest);
    total = 8;
    for (int &w : widths) {
      w = std::min(w, widest);
      total += w + 2;
    }
  }
  content_ = total;
  offset_ = std::clamp(offset_, 0, std::max(0, content_ - width()));
  int x = 6 - offset_;
  for (int i = 0; i < tabs_.size(); i++) {
    tabs_[i].rect = QRect(x, 4, widths[i], height() - 8);
    x += widths[i] + 2;
  }
}

QRect TabStrip::tabRect(int index) const {
  for (const Tab &t : tabs_)
    if (t.index == index)
      return t.rect;
  return QRect();
}

QRect TabStrip::closeRect(int index) const {
  const QRect r = tabRect(index);
  return r.isNull() ? r : QRect(r.right() - 22, r.top() + (r.height() - 18) / 2, 18, 18);
}

int TabStrip::tabAt(const QPoint &pos) const {
  for (const Tab &t : tabs_)
    if (t.rect.contains(pos))
      return t.index;
  return -1;
}

void TabStrip::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setFont(Theme::font(13));
  const QFontMetrics fm(p.font());
  for (const Tab &t : tabs_) {
    const bool hot = t.index == hovered_;
    // in a split view only the active document has the full highlight
    const bool strong = t.shown && (t.current || !model_->split());
    if (t.shown || hot) {
      p.setPen(Qt::NoPen);
      p.setBrush(strong ? c.active : c.hover);
      p.drawRoundedRect(t.rect, Theme::kRadius - 1, Theme::kRadius - 1);
    }
    const QColor color = strong || hot ? c.text : c.muted;
    icons::paint(&p, QRectF(t.rect.left() + 9, t.rect.top() + (t.rect.height() - 14) / 2.0, 14, 14), icons::resolve(t.icon),
                 color);
    // a dot in place of the close button: edits that are not saved
    const auto *editor = qobject_cast<const SoundingEditorModel *>(model_->document(t.index));
    const bool unsaved = editor != nullptr && editor->editCount() > 0 && !(hot && closeHovered_);
    const bool close = hot || strong || unsaved;
    const int right = close ? t.rect.right() - 24 : t.rect.right() - 8;
    const QRect text(t.rect.left() + 30, t.rect.top(), right - t.rect.left() - 30, t.rect.height());
    p.setPen(color);
    p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(t.title, Qt::ElideMiddle, text.width()));
    if (close) {
      const QRect r = closeRect(t.index);
      const bool over = hot && closeHovered_;
      if (unsaved) {
        p.setPen(Qt::NoPen);
        p.setBrush(c.warning);
        p.drawEllipse(QRectF(r).center(), 3.5, 3.5);
        continue;
      }
      if (over) {
        p.setPen(Qt::NoPen);
        p.setBrush(c.borderStrong);
        p.drawRoundedRect(r, 4, 4);
      }
      icons::paint(&p, QRectF(r).adjusted(3, 3, -3, -3), QStringLiteral("x"), over ? c.text : c.faint);
    }
  }
}

void TabStrip::mousePressEvent(QMouseEvent *event) {
  pressed_ = tabAt(event->pos());
  if (pressed_ >= 0 && event->button() == Qt::LeftButton && !closeRect(pressed_).contains(event->pos()))
    model_->setCurrentIndex(pressed_);
}

void TabStrip::mouseReleaseEvent(QMouseEvent *event) {
  const int index = tabAt(event->pos());
  if (index < 0 || index != pressed_)
    return;
  pressed_ = -1;
  if (event->button() == Qt::MiddleButton ||
      (event->button() == Qt::LeftButton && closeRect(index).contains(event->pos())))
    model_->close(index);
}

void TabStrip::mouseMoveEvent(QMouseEvent *event) {
  hovered_ = tabAt(event->pos());
  closeHovered_ = hovered_ >= 0 && closeRect(hovered_).contains(event->pos());
  update();
}

void TabStrip::leaveEvent(QEvent *) {
  hovered_ = -1;
  update();
}

void TabStrip::wheelEvent(QWheelEvent *event) {
  const QPoint d = event->angleDelta();
  offset_ -= (d.x() != 0 ? d.x() : d.y()) / 2;
  layoutTabs();
  update();
  event->accept();
}

void TabStrip::resizeEvent(QResizeEvent *) { refresh(); }

bool TabStrip::event(QEvent *event) {
  if (event->type() == QEvent::ToolTip) {
    auto *help = static_cast<QHelpEvent *>(event);
    const int index = tabAt(help->pos());
    if (index < 0) {
      QToolTip::hideText();
    } else {
      const QString argument = model_->argument(index);
      const QString title = model_->index(index).data(WorkspaceModel::TitleRole).toString();
      const bool path = argument.contains(QLatin1Char('/')) || argument.contains(QLatin1Char('\\'));
      QToolTip::showText(help->globalPos(), path ? argument : title, this);
    }
    return true;
  }
  return QWidget::event(event);
}

void TabStrip::contextMenuEvent(QContextMenuEvent *event) {
  const int index = tabAt(event->pos());
  if (index < 0)
    return;
  const QString workspace = model_->index(index).data(WorkspaceModel::WorkspaceRole).toString();
  const int other = group_ == 0 ? 1 : 0;
  auto *menu = new Menu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose, true);
  menu->add(group_ == 0 ? tr("Show on the right") : tr("Move to the left"),
            [this, index, other]() { model_->moveToGroup(index, other); }, group_ == 1 || tabs_.size() > 1);
  if (workspace == QLatin1String("grid"))
    menu->add(tr("Open in 3D"), [this, index, other]() { app_->openTerrain(model_->argument(index), other); });
  menu->addSeparator();
  menu->add(tr("Close"), [this, index]() { model_->close(index); });
  menu->add(tr("Close the others"), [this, index]() {
    for (int i = model_->count() - 1; i >= 0; i--)
      if (i != index && model_->group(i) == group_)
        model_->close(i);
  }, tabs_.size() > 1);
  menu->popup(event->globalPos());
}

// ---------------------------------------------------------------------------

DocumentArea::DocumentArea(AppController *app, QWidget *parent)
    : QWidget(parent), app_(app), model_(app->workspaceModel()) {
  setObjectName(QStringLiteral("documentArea"));
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  splitter_ = new QSplitter(Qt::Horizontal, this);
  splitter_->setHandleWidth(1);
  splitter_->setChildrenCollapsible(false);
  layout->addWidget(splitter_);
  for (int g = 0; g < 2; g++) {
    Group &group = groups_[g];
    group.widget = new QWidget(splitter_);
    setRegion(group.widget, "surface");
    group.widget->setMinimumWidth(260);
    auto *column = new QVBoxLayout(group.widget);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 6, 0);
    row->setSpacing(2);
    group.tabs = new TabStrip(app, g, group.widget);
    group.tabs->setObjectName(g == 0 ? QStringLiteral("documentTabs") : QStringLiteral("documentTabsRight"));
    row->addWidget(group.tabs, 1);
    group.split = new IconButton(g == 0 ? QStringLiteral("columns-2") : QStringLiteral("x"),
                                 g == 0 ? tr("Show the document on the right (split view)") : tr("Join the split view"),
                                 group.widget);
    group.split->setObjectName(g == 0 ? QStringLiteral("splitButton") : QStringLiteral("joinButton"));
    group.split->setExtent(26, 15);
    row->addWidget(group.split);
    column->addLayout(row);
    column->addWidget(separator(Qt::Horizontal, group.widget));
    group.stack = new QStackedWidget(group.widget);
    column->addWidget(group.stack, 1);
    connect(group.split, &QAbstractButton::clicked, this, [this, g]() {
      if (g == 0)
        model_->moveToGroup(model_->primaryIndex(), 1);
      else
        model_->unsplit();
    });
  }
  groups_[1].widget->hide();
  connect(model_, &WorkspaceModel::countChanged, this, &DocumentArea::schedule);
  connect(model_, &WorkspaceModel::currentChanged, this, &DocumentArea::schedule);
  connect(model_, &WorkspaceModel::layoutChanged, this, &DocumentArea::schedule);
  connect(model_, &QAbstractItemModel::dataChanged, this, &DocumentArea::schedule);
  connect(model_, &QAbstractItemModel::modelReset, this, &DocumentArea::schedule);
  qApp->installEventFilter(this);
  sync();
}

bool DocumentArea::eventFilter(QObject *object, QEvent *event) {
  // a press anywhere in a group makes its document the active one
  if (event->type() == QEvent::MouseButtonPress && model_->split() && object->isWidgetType()) {
    auto *widget = static_cast<QWidget *>(object);
    for (int g = 0; g < 2; g++)
      if (groups_[g].stack->isAncestorOf(widget)) {
        const int shown = g == 0 ? model_->primaryIndex() : model_->secondaryIndex();
        if (shown >= 0 && shown != model_->currentIndex())
          model_->setCurrentIndex(shown);
      }
  }
  return QWidget::eventFilter(object, event);
}

void DocumentArea::schedule() {
  // the model emits several signals for one change
  if (scheduled_)
    return;
  scheduled_ = true;
  QMetaObject::invokeMethod(this, &DocumentArea::sync, Qt::QueuedConnection);
}

void DocumentArea::sync() {
  scheduled_ = false;
  // drop the pages of closed tabs and of replaced documents
  QSet<int> open;
  for (int i = 0; i < model_->count(); i++) {
    const int uid = model_->index(i).data(WorkspaceModel::UidRole).toInt();
    open.insert(uid);
    const auto page = pages_.find(uid);
    if (page != pages_.end() && page->document != model_->document(i)) {
      delete page->widget.data();
      pages_.erase(page);
    }
  }
  for (const int uid : pages_.keys())
    if (!open.contains(uid)) {
      delete pages_[uid].widget.data();
      pages_.remove(uid);
    }

  const bool split = model_->split();
  if (split && groups_[1].widget->isHidden()) {
    groups_[1].widget->show();
    splitter_->setSizes({width() / 2, width() / 2});
  } else if (!split) {
    groups_[1].widget->hide();
  }
  for (int g = 0; g < 2; g++) {
    Group &group = groups_[g];
    group.tabs->refresh();
    const int shown = g == 0 ? model_->primaryIndex() : model_->secondaryIndex();
    if (shown < 0)
      continue;
    const QModelIndex index = model_->index(shown);
    const int uid = index.data(WorkspaceModel::UidRole).toInt();
    Page &page = pages_[uid];
    if (page.widget.isNull()) {
      page.document = model_->document(shown);
      page.widget = createPage(app_, index.data(WorkspaceModel::UrlRole).toString(), page.document.data(),
                               model_->argument(shown), group.stack);
    }
    if (group.stack->indexOf(page.widget) < 0)
      group.stack->addWidget(page.widget);
    group.stack->setCurrentWidget(page.widget);
  }
  int left = 0;
  for (int i = 0; i < model_->count(); i++)
    left += model_->group(i) == 0 ? 1 : 0;
  groups_[0].split->setEnabled(left > 1);
}

}  // namespace mbstudio::ui
