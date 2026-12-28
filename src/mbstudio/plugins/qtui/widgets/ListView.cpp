#include "ListView.h"

#include <QContextMenuEvent>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMetaMethod>
#include <QMouseEvent>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QToolTip>

#include "Theme.h"

namespace mbstudio::ui {

namespace {

constexpr int kPadding = 8;
constexpr int kInset = 6;  // of the rounded highlight from the edge of the list
constexpr int kActionSize = 22;
constexpr int kHeading = 28;
constexpr int kTwoLines = 44;

}  // namespace

class ListView::Delegate : public QStyledItemDelegate {
 public:
  explicit Delegate(ListView *view) : QStyledItemDelegate(view), view_(view) {}

  bool startsSection(const QModelIndex &index, const Row &row) const {
    if (row.section.isEmpty())
      return false;
    return index.row() == 0 || view_->row(index.sibling(index.row() - 1, 0)).section != row.section;
  }

  QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const override {
    const Row row = view_->row(index);
    const int base = !row.subtitle.isEmpty() ? kTwoLines : view_->passive_ ? 22 : Theme::kRow;
    return QSize(100, base + (startsSection(index, row) ? kHeading : 0));
  }

  // the part of an item that is the row (without the heading above it)
  QRect rowRect(const QRect &item, const QModelIndex &index, const Row &row) const {
    return item.adjusted(kInset, startsSection(index, row) ? kHeading : 0, -kInset, 0);
  }

  QVector<QRect> actionRects(const QRect &row, const Row &spec) const {
    QVector<QRect> out;
    int x = row.right() - 3;
    for (int i = static_cast<int>(spec.actions.size()) - 1; i >= 0; i--) {
      x -= kActionSize;
      out.prepend(QRect(x, row.top() + (row.height() - kActionSize) / 2, kActionSize, kActionSize));
      x -= 2;
    }
    return out;
  }

  void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
    const Colors &c = Theme::colors();
    const Row row = view_->row(index);
    const QRect r = rowRect(option.rect, index, row);
    const bool hot = view_->hovered_ == index && !view_->passive_;
    const bool current = view_->hasFocus() && view_->currentIndex() == index && !view_->passive_ && view_->keyboardPicks_;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    if (r.top() > option.rect.top()) {
      p->setFont(Theme::font(12, QFont::Medium));
      p->setPen(c.faint);
      p->drawText(QRect(r.left() + kPadding, option.rect.top() + 4, r.width(), kHeading - 4),
                  Qt::AlignLeft | Qt::AlignVCenter, row.section);
    }
    if (row.selected || hot || current) {
      p->setPen(Qt::NoPen);
      p->setBrush(row.selected ? c.active : c.hover);
      p->drawRoundedRect(QRectF(r).adjusted(0, 0.5, 0, -0.5), Theme::kRadius - 1, Theme::kRadius - 1);
    }
    if (row.dim)
      p->setOpacity(0.55);

    int x = r.left() + kPadding + row.indent;
    int right = r.right() - kPadding;
    if (row.leadWidth > 0) {
      p->setFont(Theme::mono(11));
      p->setPen(c.faint);
      p->drawText(QRect(x, r.top(), row.leadWidth, r.height()), Qt::AlignLeft | Qt::AlignVCenter, row.lead);
      x += row.leadWidth + 10;
    }
    if (!row.icon.isEmpty()) {
      const QRectF box(x, r.top() + (r.height() - 15) / 2.0, 15, 15);
      icons::paint(p, box, row.icon, row.iconColor.isValid() ? row.iconColor : row.selected ? c.text : c.muted,
                   row.spinning ? view_->angle_ : 0);
      x += 15 + 9;
    }

    // from the right: actions, trailing text, badge
    const QVector<QRect> actions = actionRects(r, row);
    bool any = false;
    for (int i = 0; i < actions.size(); i++) {
      const RowAction &a = row.actions[i];
      if (!hot && !a.pinned)
        continue;
      any = true;
      const bool over = hot && view_->hoveredAction_ == i;
      if (over) {
        p->setPen(Qt::NoPen);
        p->setBrush(row.selected ? c.borderStrong : c.active);
        p->drawRoundedRect(actions[i], 4, 4);
      }
      icons::paint(p, QRectF(actions[i]).adjusted(4, 4, -4, -4), a.icon,
                   over ? c.text : a.color.isValid() ? a.color : c.muted);
      right = std::min(right, actions[i].left() - 6);
    }
    if (!row.trailing.isEmpty() && (!any || !row.subtitle.isEmpty() || !hot)) {
      p->setFont(Theme::font(12));
      const QFontMetrics fm(p->font());
      const int w = std::min(fm.horizontalAdvance(row.trailing) + 2, std::max(0, (right - x) / 2));
      p->setPen(c.faint);
      p->drawText(QRect(right - w, r.top(), w, r.height()), Qt::AlignRight | Qt::AlignVCenter,
                  fm.elidedText(row.trailing, row.trailing.contains(QLatin1Char('/')) ? Qt::ElideMiddle : Qt::ElideRight, w));
      right -= w + 10;
    }
    if (!row.badge.isEmpty()) {
      p->setFont(Theme::font(11, QFont::Medium));
      const QFontMetrics fm(p->font());
      const int w = fm.horizontalAdvance(row.badge) + 12;
      const QRectF box(right - w, r.top() + (r.height() - 18) / 2.0, w, 18);
      const QColor color = row.badgeColor.isValid() ? row.badgeColor : c.muted;
      QColor fill = color;
      fill.setAlphaF(0.14);
      p->setPen(Qt::NoPen);
      p->setBrush(fill);
      p->drawRoundedRect(box, 5, 5);
      p->setPen(color);
      p->drawText(box, Qt::AlignCenter, row.badge);
      right -= w + 8;
    }

    const int width = std::max(0, right - x);
    p->setFont(row.mono ? Theme::mono(12) : Theme::font(13));
    const QFontMetrics fm(p->font());
    p->setPen(row.titleColor.isValid() ? row.titleColor : c.text);
    const bool two = !row.subtitle.isEmpty();
    const QRect title(x, two ? r.top() + 4 : r.top(), width, two ? 19 : r.height());
    p->drawText(title, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(row.title, Qt::ElideMiddle, width));
    if (two) {
      p->setFont(Theme::font(12));
      p->setPen(row.subtitleColor.isValid() ? row.subtitleColor : c.faint);
      p->drawText(QRect(x, r.top() + 22, width, 17), Qt::AlignLeft | Qt::AlignVCenter,
                  QFontMetrics(p->font()).elidedText(row.subtitle, Qt::ElideRight, width));
    }
    p->restore();
  }

 private:
  ListView *view_;
};

ListView::ListView(QWidget *parent) : QListView(parent) {
  setItemDelegate(new Delegate(this));
  setSelectionMode(QAbstractItemView::NoSelection);
  setEditTriggers(QAbstractItemView::NoEditTriggers);
  setFrameShape(QFrame::NoFrame);
  setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setMouseTracking(true);
  setFocusPolicy(Qt::StrongFocus);
  viewport()->setAutoFillBackground(false);
  spin_.setInterval(60);
  connect(&spin_, &QTimer::timeout, this, [this]() {
    angle_ = (angle_ + 24) % 360;
    viewport()->update();
  });
}

void ListView::setRowFunction(RowFunction function) { function_ = std::move(function); }

Row ListView::row(const QModelIndex &index) const { return function_ && index.isValid() ? function_(index) : Row(); }

void ListView::setPlaceholder(const QString &text) {
  placeholder_ = text;
  viewport()->update();
}

int ListView::contentHeight() const {
  int height = 0;
  if (model() != nullptr)
    for (int i = 0; i < model()->rowCount(); i++)
      height += sizeHintForRow(i);
  return height;
}

QRect ListView::actionRect(const QModelIndex &index, int action) const {
  const Row spec = row(index);
  const auto *delegate = static_cast<const Delegate *>(itemDelegate());
  const QVector<QRect> rects = delegate->actionRects(delegate->rowRect(visualRect(index), index, spec), spec);
  for (int i = 0; i < rects.size(); i++)
    if (spec.actions[i].id == action)
      return rects[i];
  return QRect();
}

int ListView::actionAt(const QModelIndex &index, const QPoint &pos) const {
  if (!index.isValid())
    return -1;
  const Row spec = row(index);
  if (spec.actions.isEmpty())
    return -1;
  const auto *delegate = static_cast<const Delegate *>(itemDelegate());
  const QVector<QRect> rects = delegate->actionRects(delegate->rowRect(visualRect(index), index, spec), spec);
  for (int i = 0; i < rects.size(); i++)
    if (rects[i].contains(pos))
      return i;
  return -1;
}

void ListView::hover(const QPoint &pos) {
  const QModelIndex index = indexAt(pos);
  const int action = actionAt(index, pos);
  if (hovered_ == index && hoveredAction_ == action)
    return;
  hovered_ = index;
  hoveredAction_ = action;
  viewport()->update();
}

void ListView::paintEvent(QPaintEvent *event) {
  QListView::paintEvent(event);
  // spin only while something that spins is there
  bool spinning = false;
  const int rows = model() != nullptr ? model()->rowCount() : 0;
  for (int i = 0; i < std::min(rows, 40) && !spinning; i++)
    spinning = row(model()->index(i, 0)).spinning;
  if (spinning != spin_.isActive())
    spinning ? spin_.start() : spin_.stop();
  if (rows > 0 || placeholder_.isEmpty())
    return;
  QPainter p(viewport());
  p.setFont(Theme::font(12));
  p.setPen(Theme::colors().faint);
  p.drawText(viewport()->rect().adjusted(16, 4, -16, -4), Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, placeholder_);
}

void ListView::mousePressEvent(QMouseEvent *event) {
  setFocus(Qt::MouseFocusReason);
  const QModelIndex index = indexAt(event->pos());
  pressedAction_ = -1;
  if (event->button() != Qt::LeftButton)
    return;
  if (!index.isValid()) {
    emit clearRequested();
    return;
  }
  pressedAction_ = actionAt(index, event->pos());
  if (pressedAction_ >= 0)
    return;
  setCurrentIndex(index);
  emit picked(index, event->modifiers());
}

void ListView::mouseReleaseEvent(QMouseEvent *event) {
  const QModelIndex index = indexAt(event->pos());
  const int action = actionAt(index, event->pos());
  if (pressedAction_ >= 0 && action == pressedAction_)
    emit actionTriggered(index, row(index).actions.value(action).id);
  pressedAction_ = -1;
}

void ListView::mouseMoveEvent(QMouseEvent *event) { hover(event->pos()); }

void ListView::leaveEvent(QEvent *event) {
  hovered_ = QModelIndex();
  hoveredAction_ = -1;
  viewport()->update();
  QListView::leaveEvent(event);
}

void ListView::mouseDoubleClickEvent(QMouseEvent *event) {
  const QModelIndex index = indexAt(event->pos());
  if (event->button() != Qt::LeftButton || !index.isValid())
    return;
  if (actionAt(index, event->pos()) >= 0) {
    mousePressEvent(event);  // two quick clicks on a button are two clicks
    return;
  }
  emit opened(index);
}

void ListView::contextMenuEvent(QContextMenuEvent *event) {
  const bool keyboard = event->reason() == QContextMenuEvent::Keyboard;
  const QModelIndex index = keyboard ? currentIndex() : indexAt(event->pos());
  if (!index.isValid())
    return;
  emit menuRequested(index, keyboard ? viewport()->mapToGlobal(visualRect(index).center()) : event->globalPos());
}

void ListView::keyPressEvent(QKeyEvent *event) {
  if (event->matches(QKeySequence::SelectAll)) {
    emit selectAllRequested();
    return;
  }
  switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
      if (currentIndex().isValid())
        emit opened(currentIndex());
      return;
    case Qt::Key_Escape: emit clearRequested(); return;
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    case Qt::Key_Home:
    case Qt::Key_End: {
      const QModelIndex before = currentIndex();
      QListView::keyPressEvent(event);
      if (keyboardPicks_ && currentIndex().isValid() && currentIndex() != before)
        emit picked(currentIndex(), event->modifiers() & Qt::ShiftModifier);
      return;
    }
    default: event->ignore(); return;
  }
}

bool ListView::event(QEvent *event) {
  // Ctrl+A belongs to the list while it has the focus, not to the menu
  if (event->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(event)->matches(QKeySequence::SelectAll) &&
      isSignalConnected(QMetaMethod::fromSignal(&ListView::selectAllRequested))) {
    event->accept();
    return true;
  }
  return QListView::event(event);
}

bool ListView::viewportEvent(QEvent *event) {
  if (event->type() == QEvent::ToolTip) {
    auto *help = static_cast<QHelpEvent *>(event);
    const QModelIndex index = indexAt(help->pos());
    const Row spec = row(index);
    const int action = actionAt(index, help->pos());
    const QString tip = action >= 0 ? spec.actions[action].tip : spec.tip;
    if (tip.isEmpty())
      QToolTip::hideText();
    else
      QToolTip::showText(help->globalPos(), tip, viewport());
    return true;
  }
  return QListView::viewportEvent(event);
}

void ListView::resizeEvent(QResizeEvent *event) {
  QListView::resizeEvent(event);
  viewport()->update();
}

}  // namespace mbstudio::ui
