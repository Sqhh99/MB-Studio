#include "Controls.h"

#include <QAction>
#include <QClipboard>
#include <QCoreApplication>
#include <QEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QPainterPath>
#include <QRegularExpressionValidator>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

#include "Theme.h"

namespace mbstudio::ui {

namespace {

QColor withAlpha(QColor c, double alpha) {
  c.setAlphaF(alpha * c.alphaF());
  return c;
}

void roundedBox(QPainter &p, const QRectF &rect, double radius, const QColor &fill, const QColor &border) {
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setPen(border.isValid() ? QPen(border, 1.0) : QPen(Qt::NoPen));
  p.setBrush(fill.isValid() ? QBrush(fill) : QBrush(Qt::NoBrush));
  p.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
}

// keyboard focus only: a clicked button needs no ring
bool focusRing(const QWidget *w) { return w->hasFocus() && w->property("keyboardFocus").toBool(); }

void trackKeyboardFocus(QWidget *w) {
  class Filter : public QObject {
   public:
    using QObject::QObject;
    bool eventFilter(QObject *object, QEvent *event) override {
      if (event->type() == QEvent::FocusIn) {
        const auto reason = static_cast<QFocusEvent *>(event)->reason();
        object->setProperty("keyboardFocus", reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason ||
                                                 reason == Qt::ShortcutFocusReason);
      }
      return false;
    }
  };
  w->installEventFilter(new Filter(w));
}

}  // namespace

// ---------------------------------------------------------------- text

QLabel *label(const QString &text, const char *role, QWidget *parent) {
  auto *l = new QLabel(text, parent);
  l->setTextFormat(Qt::PlainText);
  if (*role != '\0')
    l->setProperty("role", QString::fromLatin1(role));
  return l;
}

QLabel *paragraph(const QString &text, const char *role, QWidget *parent) {
  QLabel *l = label(text, role, parent);
  l->setWordWrap(true);
  l->setMinimumWidth(40);
  return l;
}

ElidedLabel::ElidedLabel(const QString &text, QWidget *parent) : QWidget(parent), text_(text) {
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  setToolTip(text);
}

void ElidedLabel::setText(const QString &text) {
  if (text == text_)
    return;
  text_ = text;
  setToolTip(text);
  updateGeometry();
  update();
}

void ElidedLabel::setMode(Qt::TextElideMode mode) {
  mode_ = mode;
  update();
}

void ElidedLabel::setAlignment(Qt::Alignment alignment) {
  alignment_ = alignment;
  update();
}

void ElidedLabel::setTextFont(const QFont &font) {
  setFont(font);
  updateGeometry();
}

void ElidedLabel::setTone(const char *tone) {
  tone_ = tone;
  update();
}

QSize ElidedLabel::sizeHint() const {
  const QFontMetrics fm(font());
  return QSize(fm.horizontalAdvance(text_) + 2, fm.height());
}

QSize ElidedLabel::minimumSizeHint() const { return QSize(20, QFontMetrics(font()).height()); }

void ElidedLabel::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  p.setFont(font());
  p.setPen(tone_ == "muted" ? c.muted : tone_ == "faint" ? c.faint : c.text);
  p.drawText(rect(), static_cast<int>(alignment_), QFontMetrics(font()).elidedText(text_, mode_, width()));
}

Glyph::Glyph(const QString &icon, int size, QWidget *parent) : QWidget(parent), icon_(icon) {
  setFixedSize(size, size);
}

void Glyph::setIconName(const QString &name) {
  icon_ = name;
  update();
}

void Glyph::setTone(const char *tone) {
  tone_ = tone;
  update();
}

void Glyph::paintEvent(QPaintEvent *) {
  if (icon_.isEmpty())
    return;
  const Colors &c = Theme::colors();
  QPainter p(this);
  icons::paint(&p, rect(), icon_,
               tone_ == "danger" ? c.danger : tone_ == "warning" ? c.warning : tone_ == "accent" ? c.accent : c.faint);
}

void setRegion(QWidget *widget, const char *region) {
  widget->setProperty("region", region);
  widget->setAttribute(Qt::WA_StyledBackground, true);
}

QWidget *separator(Qt::Orientation orientation, QWidget *parent) {
  class Line : public QWidget {
   public:
    using QWidget::QWidget;

   protected:
    void paintEvent(QPaintEvent *) override { QPainter(this).fillRect(rect(), Theme::colors().border); }
  };
  auto *line = new Line(parent);
  if (orientation == Qt::Horizontal) {
    line->setFixedHeight(1);
    line->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  } else {
    line->setFixedWidth(1);
    line->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
  }
  return line;
}

// ------------------------------------------------------------- buttons

Button::Button(const QString &text, Variant variant, QWidget *parent) : QAbstractButton(parent), variant_(variant) {
  setText(text);
  setCursor(Qt::ArrowCursor);
  setFocusPolicy(Qt::StrongFocus);
  setAttribute(Qt::WA_Hover, true);
  setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
  trackKeyboardFocus(this);
}

void Button::setIconName(const QString &name) {
  icon_ = name;
  updateGeometry();
  update();
}

QSize Button::sizeHint() const {
  const QFontMetrics fm(Theme::font(13, QFont::Medium));
  return QSize(fm.horizontalAdvance(text()) + 24 + (icon_.isEmpty() ? 0 : 20), Theme::kControl);
}

void Button::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  const bool on = isEnabled();
  const bool hot = on && underMouse();
  const bool down = on && isDown();
  QColor fill, border, text = c.text;
  if (variant_ == Primary) {
    fill = on ? withAlpha(c.primary, down ? 0.78 : hot ? 0.88 : 1.0) : c.active;
    text = on ? c.primaryText : c.faint;
  } else if (variant_ == Outline) {
    fill = down ? c.active : hot ? c.hover : c.base;
    border = c.borderStrong;
  } else {
    fill = down ? c.active : hot ? c.hover : QColor();
    text = hot ? c.text : c.muted;
  }
  if (!on && variant_ != Primary)
    text = withAlpha(c.faint, 0.7);
  roundedBox(p, rect(), Theme::kRadius, fill, focusRing(this) ? c.accent : border);
  const QFont font = Theme::font(13, QFont::Medium);
  const QFontMetrics fm(font);
  p.setFont(font);
  p.setPen(text);
  int content = fm.horizontalAdvance(this->text()) + (icon_.isEmpty() ? 0 : 20);
  content = std::min(content, width() - 12);
  int x = (width() - content) / 2;
  if (!icon_.isEmpty()) {
    icons::paint(&p, QRectF(x, (height() - 14) / 2.0, 14, 14), icon_, text);
    x += 20;
  }
  p.drawText(QRect(x, 0, width() - x - 6, height()), Qt::AlignLeft | Qt::AlignVCenter,
             fm.elidedText(this->text(), Qt::ElideRight, width() - x - 6));
}

IconButton::IconButton(const QString &icon, const QString &tip, QWidget *parent)
    : QAbstractButton(parent), icon_(icon) {
  setToolTip(tip);
  setAccessibleName(tip);
  setFocusPolicy(Qt::TabFocus);
  setAttribute(Qt::WA_Hover, true);
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  trackKeyboardFocus(this);
}

void IconButton::setIconName(const QString &name) {
  if (icon_ == name)
    return;
  icon_ = name;
  update();
}

void IconButton::setExtent(int size, int iconSize) {
  extent_ = size;
  iconSize_ = iconSize;
  updateGeometry();
}

void IconButton::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  const bool hot = isEnabled() && underMouse();
  const QColor fill = isEnabled() && (isDown() || isChecked()) ? c.active : hot ? c.hover : QColor();
  const QColor border = focusRing(this) ? c.accent : QColor();
  if (fill.isValid() || border.isValid())
    roundedBox(p, rect(), Theme::kRadius - 1, fill, border);
  const QColor color = !isEnabled() ? withAlpha(c.faint, 0.5) : hot || isChecked() ? c.text : c.muted;
  icons::paint(&p, QRectF((width() - iconSize_) / 2.0, (height() - iconSize_) / 2.0, iconSize_, iconSize_), icon_, color);
}

Switch::Switch(const QString &text, QWidget *parent) : QAbstractButton(parent) {
  setText(text);
  setCheckable(true);
  setFocusPolicy(Qt::StrongFocus);
  QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  policy.setHeightForWidth(true);
  setSizePolicy(policy);
  trackKeyboardFocus(this);
}

QSize Switch::sizeHint() const {
  const QFontMetrics fm(Theme::font());
  return QSize(fm.horizontalAdvance(text()) + 42, 24);
}

QSize Switch::minimumSizeHint() const { return QSize(90, 24); }

int Switch::heightForWidth(int width) const {
  const QFontMetrics fm(Theme::font());
  const QRect r = fm.boundingRect(QRect(0, 0, std::max(20, width - 42), 1000), Qt::TextWordWrap, text());
  return std::max(24, r.height() + 6);
}

void Switch::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setFont(Theme::font());
  p.setPen(isEnabled() ? c.text : c.faint);
  p.drawText(QRect(0, 0, width() - 42, height()), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, text());
  const QRectF track(width() - 30, (height() - 16) / 2.0, 28, 16);
  QColor fill = isChecked() ? c.accent : c.borderStrong;
  if (!isEnabled())
    fill = c.active;
  p.setPen(focusRing(this) ? QPen(c.text, 1.0) : QPen(Qt::NoPen));
  p.setBrush(fill);
  p.drawRoundedRect(track, 8, 8);
  p.setPen(Qt::NoPen);
  p.setBrush(QColor(Qt::white));
  p.drawEllipse(QRectF(isChecked() ? track.right() - 14 : track.left() + 2, track.top() + 2, 12, 12));
}

Select::Select(QWidget *parent) : QAbstractButton(parent) {
  setFocusPolicy(Qt::StrongFocus);
  setAttribute(Qt::WA_Hover, true);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  trackKeyboardFocus(this);
  connect(this, &QAbstractButton::clicked, this, &Select::openMenu);
}

void Select::setItems(const QStringList &items) {
  items_ = items;
  updateGeometry();
  update();
}

void Select::setCurrentIndex(int index) {
  current_ = index;
  setText(items_.value(index));
  setAccessibleDescription(text());
  update();
}

QSize Select::sizeHint() const {
  const QFontMetrics fm(Theme::font());
  int w = 60;
  for (const QString &item : items_)
    w = std::max(w, fm.horizontalAdvance(item));
  return QSize(std::min(w, 260) + 40, Theme::kControl);
}

void Select::openMenu() {
  if (items_.isEmpty())
    return;
  auto *menu = new Menu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose, true);
  menu->setMinimumWidth(width());
  QAction *current = nullptr;
  for (int i = 0; i < items_.size(); i++) {
    QAction *a = menu->addChoice(items_[i], i == current_, [this, i]() {
      setCurrentIndex(i);
      emit activated(i);
    });
    if (i == current_)
      current = a;
  }
  if (current != nullptr)
    menu->setActiveAction(current);
  menu->popup(mapToGlobal(QPoint(0, height() + 3)));
}

void Select::keyPressEvent(QKeyEvent *event) {
  // Up and Down change the value without opening the menu
  const int step = event->key() == Qt::Key_Down ? 1 : event->key() == Qt::Key_Up ? -1 : 0;
  if (step != 0 && (event->modifiers() & Qt::AltModifier) == 0) {
    const int next = std::clamp(current_ + step, 0, static_cast<int>(items_.size()) - 1);
    if (next != current_ && !items_.isEmpty()) {
      setCurrentIndex(next);
      emit activated(next);
    }
    return;
  }
  if (step != 0 || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
    openMenu();
    return;
  }
  QAbstractButton::keyPressEvent(event);
}

void Select::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  const bool hot = isEnabled() && underMouse();
  roundedBox(p, rect(), Theme::kRadius, isDown() ? c.active : hot ? c.hover : c.base,
             focusRing(this) ? c.accent : c.borderStrong);
  p.setFont(Theme::font());
  p.setPen(isEnabled() ? c.text : c.faint);
  const QRect area = rect().adjusted(9, 0, -26, 0);
  p.drawText(area, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(Theme::font()).elidedText(text(), Qt::ElideRight, area.width()));
  icons::paint(&p, QRectF(width() - 21, (height() - 14) / 2.0, 14, 14), QStringLiteral("chevrons-up-down"), c.faint);
}

Segmented::Segmented(QWidget *parent) : QWidget(parent), layout_(new QHBoxLayout(this)) {
  layout_->setContentsMargins(0, 0, 0, 0);
  layout_->setSpacing(1);
}

void Segmented::add(QAbstractButton *button) {
  const int index = static_cast<int>(buttons_.size());
  button->setCheckable(true);
  buttons_ << button;
  layout_->addWidget(button);
  connect(button, &QAbstractButton::clicked, this, [this, index]() {
    setCurrentIndex(index);
    emit activated(index);
  });
}

void Segmented::addIcon(const QString &icon, const QString &tip) { add(new IconButton(icon, tip, this)); }

void Segmented::addText(const QString &text) {
  // a checkable ghost button
  class Tab : public Button {
   public:
    Tab(const QString &text, QWidget *parent) : Button(text, Ghost, parent) {}

   protected:
    void paintEvent(QPaintEvent *) override {
      const Colors &c = Theme::colors();
      QPainter p(this);
      if (isChecked() || underMouse())
        roundedBox(p, rect(), Theme::kRadius - 1, isChecked() ? c.active : c.hover, focusRing(this) ? c.accent : QColor());
      p.setFont(Theme::font(12, QFont::Medium));
      p.setPen(isChecked() || underMouse() ? c.text : c.muted);
      p.drawText(rect(), Qt::AlignCenter, text());
    }
  };
  auto *tab = new Tab(text, this);
  tab->setFixedHeight(24);
  add(tab);
}

void Segmented::setCurrentIndex(int index) {
  current_ = index;
  for (int i = 0; i < buttons_.size(); i++)
    buttons_[i]->setChecked(i == index);
}

// ------------------------------------------------------------- inputs

NumberEdit::NumberEdit(bool integer, QWidget *parent)
    : QLineEdit(parent),
      integer_(integer),
      minimum_(-std::numeric_limits<double>::max()),
      maximum_(std::numeric_limits<double>::max()),
      unit_(label(QString(), "faint", this)) {
  setValidator(new QRegularExpressionValidator(
      QRegularExpression(integer ? QStringLiteral("-?\\d{0,9}") : QStringLiteral("-?\\d{0,9}([.,]\\d{0,9})?")), this));
  setInputMethodHints(Qt::ImhFormattedNumbersOnly);
  unit_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
  connect(this, &QLineEdit::editingFinished, this, &NumberEdit::commit);
}

void NumberEdit::setRange(double minimum, double maximum) {
  minimum_ = minimum;
  maximum_ = maximum;
}

void NumberEdit::setUnit(const QString &unit) {
  unit_->setText(unit);
  unit_->adjustSize();
  setTextMargins(0, 0, unit.isEmpty() ? 0 : unit_->sizeHint().width() + 4, 0);
  unit_->move(width() - unit_->sizeHint().width() - 9, (height() - unit_->sizeHint().height()) / 2);
}

void NumberEdit::resizeEvent(QResizeEvent *event) {
  QLineEdit::resizeEvent(event);
  unit_->move(width() - unit_->sizeHint().width() - 9, (height() - unit_->sizeHint().height()) / 2);
}

void NumberEdit::setValue(double value) {
  value_ = value;
  const QString text = QString::number(value, 'g', 12);
  if (this->text() != text)
    setText(text);
}

void NumberEdit::commit() {
  bool ok = false;
  double v = text().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
  if (!ok) {
    setValue(value_);
    return;
  }
  v = std::clamp(v, minimum_, maximum_);
  if (integer_)
    v = std::round(v);
  const bool changed = v != value_;
  setValue(v);
  if (changed)
    emit valueEdited(v);
}

void NumberEdit::keyPressEvent(QKeyEvent *event) {
  if (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down) {
    commit();
    // a step of the order of magnitude of the value
    const double magnitude = std::fabs(value_) >= 10.0 || integer_ ? 1.0 : std::fabs(value_) >= 1.0 ? 0.1 : 0.01;
    const double factor = event->modifiers() & Qt::ShiftModifier ? 10.0 : 1.0;
    setText(QString::number(value_ + (event->key() == Qt::Key_Up ? 1.0 : -1.0) * magnitude * factor, 'g', 12));
    commit();
    return;
  }
  QLineEdit::keyPressEvent(event);
}

PathEdit::PathEdit(Kind kind, const QString &title, QWidget *parent) : QWidget(parent), edit_(new QLineEdit(this)) {
  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(4);
  layout->addWidget(edit_, 1);
  auto *browse = new IconButton(kind == Folder ? QStringLiteral("folder") : QStringLiteral("file"), tr("Browse…"), this);
  layout->addWidget(browse);
  edit_->setClearButtonEnabled(false);
  connect(edit_, &QLineEdit::editingFinished, this, [this]() { emit pathEdited(path()); });
  connect(browse, &QAbstractButton::clicked, this, [this, kind, title]() {
    auto *dialog = new QFileDialog(window(), title, path());
    dialog->setAttribute(Qt::WA_DeleteOnClose, true);
    dialog->setFileMode(kind == Folder ? QFileDialog::Directory : QFileDialog::ExistingFile);
    if (kind == Folder)
      dialog->setOption(QFileDialog::ShowDirsOnly, true);
    connect(dialog, &QFileDialog::fileSelected, this, [this](const QString &file) {
      setPath(file);
      emit pathEdited(file);
    });
    dialog->open();
  });
}

void PathEdit::setPath(const QString &path) {
  if (edit_->text() != path)
    edit_->setText(path);
}

SearchEdit::SearchEdit(const QString &placeholder, QWidget *parent) : QWidget(parent), edit_(new QLineEdit(this)) {
  setFixedHeight(Theme::kControl);
  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(24, 0, 2, 0);
  layout->addWidget(edit_);
  edit_->setProperty("bare", true);
  edit_->setPlaceholderText(placeholder);
  edit_->installEventFilter(this);
  setFocusProxy(edit_);
}

bool SearchEdit::eventFilter(QObject *object, QEvent *event) {
  if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)
    update();
  return QWidget::eventFilter(object, event);
}

void SearchEdit::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  if (!property("flat").toBool())  // in the command palette the card is its frame
    roundedBox(p, rect(), Theme::kRadius, c.base, edit_->hasFocus() ? c.accent : c.borderStrong);
  icons::paint(&p, QRectF(9, (height() - 14) / 2.0, 14, 14), QStringLiteral("search"), c.faint);
}

Slider::Slider(QWidget *parent) : QSlider(Qt::Horizontal, parent) {
  setFocusPolicy(Qt::StrongFocus);
  setAttribute(Qt::WA_Hover, true);
  trackKeyboardFocus(this);
}

int Slider::valueAt(double x) const {
  const double t = std::clamp((x - 7.0) / std::max(1.0, width() - 14.0), 0.0, 1.0);
  return minimum() + static_cast<int>(std::lround(t * (maximum() - minimum())));
}

void Slider::mousePressEvent(QMouseEvent *event) {
  if (event->button() != Qt::LeftButton)
    return;
  setSliderDown(true);
  setSliderPosition(valueAt(event->position().x()));
}

void Slider::mouseMoveEvent(QMouseEvent *event) {
  if (isSliderDown())
    setSliderPosition(valueAt(event->position().x()));
}

void Slider::mouseReleaseEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton)
    setSliderDown(false);  // emits sliderReleased
}

void Slider::wheelEvent(QWheelEvent *event) { event->ignore(); }

void Slider::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  const double t = maximum() > minimum() ? double(sliderPosition() - minimum()) / (maximum() - minimum()) : 0.0;
  const double x = 7.0 + t * (width() - 14.0), y = height() / 2.0;
  p.setPen(Qt::NoPen);
  p.setBrush(c.borderStrong);
  p.drawRoundedRect(QRectF(0, y - 1.5, width(), 3), 1.5, 1.5);
  p.setBrush(isEnabled() ? c.accent : c.faint);
  p.drawRoundedRect(QRectF(0, y - 1.5, x, 3), 1.5, 1.5);
  p.setBrush(QColor(Qt::white));
  p.setPen(QPen(focusRing(this) || isSliderDown() ? c.accent : c.borderStrong, 1.0));
  p.drawEllipse(QPointF(x, y), 6.0, 6.0);
}

SliderRow::SliderRow(const QString &labelText, double minimum, double maximum, double step, const QString &text,
                     int decimals, QWidget *parent)
    : QWidget(parent), minimum_(minimum), step_(step), text_(text), decimals_(decimals), slider_(new Slider(this)) {
  auto *grid = new QGridLayout(this);
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setVerticalSpacing(0);
  value_ = label(QString(), "muted", this);
  grid->addWidget(label(labelText, "", this), 0, 0);
  grid->addWidget(value_, 0, 1, Qt::AlignRight);
  grid->addWidget(slider_, 1, 0, 1, 2);
  slider_->setAccessibleName(labelText);
  slider_->setRange(0, static_cast<int>(std::lround((maximum - minimum) / step)));
  connect(slider_, &QSlider::valueChanged, this, [this](int v) {
    const double value = minimum_ + v * step_;
    showValue(value);
    emit valueEdited(value);
    if (!slider_->isSliderDown())
      emit released(value);
  });
  connect(slider_, &QSlider::sliderReleased, this, [this]() { emit released(minimum_ + slider_->value() * step_); });
}

void SliderRow::showValue(double value) { value_->setText(text_.arg(QString::number(value, 'f', decimals_))); }

void SliderRow::setValue(double value) {
  showValue(value);
  if (slider_->isSliderDown())
    return;
  const QSignalBlocker block(slider_);
  slider_->setValue(static_cast<int>(std::lround((value - minimum_) / step_)));
}

// ------------------------------------------------------ feedback, layout

Spinner::Spinner(int size, QWidget *parent) : QWidget(parent) {
  setFixedSize(size, size);
  timer_.setInterval(60);
  connect(&timer_, &QTimer::timeout, this, [this]() {
    angle_ = (angle_ + 24) % 360;
    update();
  });
}

void Spinner::showEvent(QShowEvent *) { timer_.start(); }
void Spinner::hideEvent(QHideEvent *) { timer_.stop(); }

void Spinner::paintEvent(QPaintEvent *) {
  QPainter p(this);
  icons::paint(&p, QRectF(0, 0, width(), height()), QStringLiteral("loader-circle"), Theme::colors().accent, angle_);
}

ColorScale::ColorScale(QWidget *parent) : QWidget(parent) {
  setAttribute(Qt::WA_TransparentForMouseEvents, true);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void ColorScale::setScale(const QVariantList &stops, const QString &low, const QString &high) {
  stops_ = stops;
  low_ = low;
  high_ = high;
  update();
}

void ColorScale::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  // on a canvas the scale has a background of its own
  roundedBox(p, rect(), Theme::kRadius, withAlpha(c.popover, 0.92), c.border);
  const QRectF bar(8, 7, width() - 16, 6);
  QLinearGradient gradient(bar.topLeft(), bar.topRight());
  for (int i = 0; i < stops_.size(); i++) {
    const QVariantMap s = stops_[i].toMap();
    const double position = s.contains(QStringLiteral("position")) ? s.value(QStringLiteral("position")).toDouble()
                                                                   : double(i) / std::max(1, int(stops_.size()) - 1);
    gradient.setColorAt(std::clamp(position, 0.0, 1.0), QColor(s.value(QStringLiteral("color")).toString()));
  }
  p.setPen(Qt::NoPen);
  p.setBrush(gradient);
  p.drawRoundedRect(bar, 3, 3);
  p.setFont(Theme::font(11));
  p.setPen(c.muted);
  const QRect text(8, 15, width() - 16, 16);
  p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, low_);
  p.drawText(text, Qt::AlignRight | Qt::AlignVCenter, high_);
}

EmptyState::EmptyState(QWidget *parent) : QWidget(parent) {
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(24, 24, 24, 24);
  layout->setSpacing(6);
  layout->addStretch(1);
  icon_ = new Glyph(QString(), 24, this);
  spinner_ = new Spinner(20, this);
  title_ = label(QString(), "title", this);
  message_ = paragraph(QString(), "muted", this);
  message_->setAlignment(Qt::AlignHCenter);
  message_->setFixedWidth(360);
  action_ = new Button(QString(), Button::Primary, this);
  layout->addWidget(icon_, 0, Qt::AlignHCenter);
  layout->addWidget(spinner_, 0, Qt::AlignHCenter);
  layout->addSpacing(4);
  layout->addWidget(title_, 0, Qt::AlignHCenter);
  layout->addWidget(message_, 0, Qt::AlignHCenter);
  layout->addSpacing(8);
  layout->addWidget(action_, 0, Qt::AlignHCenter);
  layout->addStretch(1);
  spinner_->hide();
  connect(action_, &QAbstractButton::clicked, this, &EmptyState::triggered);
}

void EmptyState::setContent(const QString &icon, const QString &title, const QString &message, const QString &action) {
  icon_->setIconName(icon);
  icon_->show();
  spinner_->hide();
  title_->setText(title);
  title_->setVisible(!title.isEmpty());
  message_->setText(message);
  action_->setText(action);
  action_->setVisible(!action.isEmpty());
  action_->updateGeometry();
}

void EmptyState::setBusy(const QString &message) {
  icon_->hide();
  spinner_->show();
  title_->hide();
  message_->setText(message);
  action_->hide();
}

FloatingBar::FloatingBar(QWidget *parent) : QWidget(parent), layout_(new QHBoxLayout(this)) {
  layout_->setContentsMargins(4, 4, 4, 4);
  layout_->setSpacing(1);
  layout_->setSizeConstraint(QLayout::SetFixedSize);
}

void FloatingBar::addWidget(QWidget *widget) { layout_->addWidget(widget); }

void FloatingBar::addSeparator() {
  layout_->addSpacing(4);
  QWidget *line = separator(Qt::Vertical, this);
  line->setFixedHeight(18);
  layout_->addWidget(line);
  layout_->addSpacing(4);
}

IconButton *FloatingBar::addButton(const QString &icon, const QString &tip, std::function<void()> action) {
  auto *button = new IconButton(icon, tip, this);
  connect(button, &QAbstractButton::clicked, this, [action = std::move(action)]() { action(); });
  layout_->addWidget(button);
  return button;
}

void FloatingBar::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  roundedBox(p, rect(), 8, c.popover, c.border);
}

Readout::Readout(QWidget *parent) : QLabel(parent) {
  setAttribute(Qt::WA_TransparentForMouseEvents, true);
  setTextFormat(Qt::PlainText);
  setFont(Theme::mono(11));
  setContentsMargins(8, 4, 8, 4);
  hide();
}

void Readout::setReadout(const QString &text) {
  if (text == this->text() && isVisible() == !text.isEmpty())
    return;
  setText(text);
  setVisible(!text.isEmpty());
  adjustSize();
}

void Readout::paintEvent(QPaintEvent *event) {
  const Colors &c = Theme::colors();
  {
    QPainter p(this);
    roundedBox(p, rect(), Theme::kRadius, withAlpha(c.popover, 0.92), c.border);
  }
  QLabel::paintEvent(event);
}

PropertyList::PropertyList(QWidget *parent) : QWidget(parent), grid_(new QGridLayout(this)) {
  grid_->setContentsMargins(0, 0, 0, 0);
  grid_->setHorizontalSpacing(12);
  grid_->setVerticalSpacing(6);
  grid_->setColumnMinimumWidth(0, 84);
  grid_->setColumnStretch(1, 1);
}

void PropertyList::set(const QString &name, const QString &value, bool mono) {
  auto it = rows_.find(name);
  if (it == rows_.end()) {
    if (value.isEmpty())
      return;
    Row row;
    row.name = label(name, "muted", this);
    // long names wrap rather than push the values aside
    if (row.name->sizeHint().width() > 110) {
      row.name->setWordWrap(true);
      row.name->setFixedWidth(110);
    }
    row.value = paragraph(QString(), "", this);
    row.value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    row.value->setFocusPolicy(Qt::NoFocus);
    row.value->setFont(mono ? Theme::mono(11) : Theme::font(12));
    const int n = grid_->rowCount();
    grid_->addWidget(row.name, n, 0, Qt::AlignTop);
    grid_->addWidget(row.value, n, 1, Qt::AlignTop);
    it = rows_.insert(name, row);
  }
  // long paths may break after their separators
  QString text = value;
  text.replace(QLatin1Char('/'), QStringLiteral("/\u200B")).replace(QLatin1Char('\\'), QStringLiteral("\\\u200B"));
  it->value->setText(text);
  it->name->setVisible(!value.isEmpty());
  it->value->setVisible(!value.isEmpty());
}

void PropertyList::clear() {
  rows_.clear();
  clearLayout(grid_);
}

class Section::Header : public QAbstractButton {
 public:
  explicit Header(const QString &title, Section *section) : QAbstractButton(section), section_(section) {
    setText(title);
    setFixedHeight(28);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover, true);
    trackKeyboardFocus(this);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addStretch(1);
  }
  QString count;
  int inset = 0;

 protected:
  void paintEvent(QPaintEvent *) override {
    const Colors &c = Theme::colors();
    QPainter p(this);
    const QColor color = underMouse() || focusRing(this) ? c.text : c.muted;
    p.setFont(Theme::font(12, QFont::Medium));
    p.setPen(color);
    const QFontMetrics fm(p.font());
    p.drawText(QRect(inset, 0, width() - inset, height()), Qt::AlignLeft | Qt::AlignVCenter, text());
    int x = inset + fm.horizontalAdvance(text()) + 6;
    if (!count.isEmpty()) {
      p.setFont(Theme::font(12));
      p.setPen(c.faint);
      p.drawText(QRect(x, 0, width() - x, height()), Qt::AlignLeft | Qt::AlignVCenter, count);
      x += fm.horizontalAdvance(count) + 6;
    }
    // the arrow appears when it is of use
    if (!section_->expanded() || underMouse() || focusRing(this))
      icons::paint(&p, QRectF(x, (height() - 12) / 2.0, 12, 12), QStringLiteral("chevron-down"), c.faint,
                   section_->expanded() ? 0.0 : -90.0);
  }

 private:
  Section *section_;
};

Section::Section(const QString &title, QWidget *parent) : QWidget(parent) {
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  header_ = new Header(title, this);
  content_ = new QWidget(this);
  body_ = new QVBoxLayout(content_);
  body_->setContentsMargins(0, 0, 0, 0);
  body_->setSpacing(8);
  layout->addWidget(header_);
  layout->addWidget(content_, 1);
  connect(header_, &QAbstractButton::clicked, this, [this]() {
    setExpanded(!expanded_);
    emit toggled(expanded_);
  });
}

void Section::setCount(const QString &count) {
  header_->count = count;
  header_->update();
}

void Section::setInset(int inset) {
  header_->inset = inset;
  header_->update();
}

void Section::addHeaderSpacing(int width) { static_cast<QHBoxLayout *>(header_->layout())->addSpacing(width); }

void Section::addHeaderWidget(QWidget *widget) { header_->layout()->addWidget(widget); }

void Section::addWidget(QWidget *widget, int stretch) { body_->addWidget(widget, stretch); }

void Section::setExpanded(bool expanded) {
  expanded_ = expanded;
  content_->setVisible(expanded);
  header_->update();
}

TitleRow::TitleRow(QWidget *parent) : QWidget(parent), title_(new ElidedLabel(QString(), this)) {
  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(1);
  title_->setTextFont(Theme::font(13, QFont::DemiBold));
  title_->setMode(Qt::ElideMiddle);
  layout->addWidget(title_, 1);
  setMinimumHeight(Theme::kControl);
}

IconButton *TitleRow::addButton(const QString &icon, const QString &tip, std::function<void()> action) {
  auto *button = new IconButton(icon, tip, this);
  button->setExtent(26, 15);
  connect(button, &QAbstractButton::clicked, this, [action = std::move(action)]() { action(); });
  layout()->addWidget(button);
  return button;
}

QWidget *labelled(const QString &text, QWidget *control, QWidget *parent) {
  auto *box = new QWidget(parent);
  auto *layout = new QVBoxLayout(box);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(5);
  QLabel *caption = label(text, "", box);
  control->setAccessibleName(text);
  layout->addWidget(caption);
  layout->addWidget(control);
  return box;
}

CodeBlock::CodeBlock(QWidget *parent) : QWidget(parent) {
  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(10, 6, 4, 6);
  layout->setSpacing(4);
  text_ = paragraph(QString(), "", this);
  text_->setFont(Theme::mono(11));
  text_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(text_, 1);
  auto *copy = new IconButton(QStringLiteral("copy"), tr("Copy"), this);
  copy->setExtent(24, 13);
  layout->addWidget(copy, 0, Qt::AlignTop);
  connect(copy, &QAbstractButton::clicked, this, [this]() { QGuiApplication::clipboard()->setText(plain_); });
}

void CodeBlock::setText(const QString &text) {
  plain_ = text;
  // program arguments have no spaces to break at: allow breaks in paths and lists
  QString shown = text;
  for (const char *c : {"/", "\\", ",", "="})
    shown.replace(QLatin1String(c), QLatin1String(c) + QChar(0x200B));
  text_->setText(shown);
}

void CodeBlock::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  roundedBox(p, rect(), Theme::kRadius, c.base, c.border);
}

Menu::Menu(QWidget *parent) : QMenu(parent) { init(); }
Menu::Menu(const QString &title, QWidget *parent) : QMenu(title, parent) { init(); }

void Menu::init() {
  // rounded corners need a window without a frame of its own
  setWindowFlags(windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
  setAttribute(Qt::WA_TranslucentBackground, true);
  setToolTipsVisible(true);
}

QAction *Menu::add(const QString &text, std::function<void()> action, bool enabled) {
  QAction *a = addAction(text);
  a->setEnabled(enabled);
  connect(a, &QAction::triggered, this, [action = std::move(action)]() { action(); });
  return a;
}

QAction *Menu::addChoice(const QString &text, bool checked, std::function<void()> action) {
  QAction *a = add(text, std::move(action));
  QPixmap mark(QSize(14, 14) * devicePixelRatioF());
  mark.setDevicePixelRatio(devicePixelRatioF());
  mark.fill(Qt::transparent);
  if (checked)
    mark = icons::pixmap(QStringLiteral("check"), 14, Theme::colors().text, devicePixelRatioF());
  a->setIcon(QIcon(mark));
  a->setProperty("checkedChoice", checked);
  return a;
}

ScrollPanel::ScrollPanel(QWidget *parent) : QScrollArea(parent) {
  setWidgetResizable(true);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setFrameShape(QFrame::NoFrame);
  auto *content = new QWidget(this);
  content->setObjectName(QStringLiteral("content"));
  body_ = new QVBoxLayout(content);
  body_->setContentsMargins(16, 12, 16, 16);
  body_->setSpacing(10);
  setWidget(content);
  viewport()->setAutoFillBackground(false);
  // the content keeps its width when the scroll bar appears
  const auto reserve = [this]() {
    QScrollBar *bar = verticalScrollBar();
    setViewportMargins(0, 0, bar->maximum() > bar->minimum() ? 0 : bar->sizeHint().width(), 0);
  };
  connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, reserve);
  reserve();
}

Toast::Toast(QWidget *parent) : QWidget(parent) {
  hide();
  timer_.setSingleShot(true);
  connect(&timer_, &QTimer::timeout, this, &QWidget::hide);
  parent->installEventFilter(this);
}

void Toast::showMessage(const QString &message) {
  message_ = message;
  setAccessibleName(message);
  place();
  show();
  raise();
  update();
  // long enough to read: errors tend to be longer
  timer_.start(std::clamp(1500 + static_cast<int>(message.size()) * 45, 3000, 8000));
}

void Toast::place() {
  const QFontMetrics fm(Theme::font());
  const int widest = std::min(560, parentWidget()->width() - 40);
  const QRect text = fm.boundingRect(QRect(0, 0, widest - 32, 400), Qt::TextWordWrap, message_);
  const QSize size(std::min(widest, text.width() + 34), text.height() + 20);
  // above the readouts at the lower edge of the views
  setGeometry((parentWidget()->width() - size.width()) / 2, parentWidget()->height() - size.height() - 92, size.width(),
              size.height());
}

bool Toast::eventFilter(QObject *object, QEvent *event) {
  if (object == parentWidget() && event->type() == QEvent::Resize && isVisible())
    place();
  return QWidget::eventFilter(object, event);
}

void Toast::mousePressEvent(QMouseEvent *) { hide(); }

void Toast::paintEvent(QPaintEvent *) {
  const Colors &c = Theme::colors();
  QPainter p(this);
  roundedBox(p, rect(), 8, c.popover, c.borderStrong);
  p.setFont(Theme::font());
  p.setPen(c.text);
  p.drawText(rect().adjusted(16, 9, -16, -9), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, message_);
}

void clearLayout(QLayout *layout) {
  while (QLayoutItem *item = layout->takeAt(0)) {
    if (QWidget *w = item->widget()) {
      w->hide();
      w->deleteLater();
    } else if (QLayout *child = item->layout()) {
      clearLayout(child);
    }
    delete item;
  }
}

QString formatNumber(const QVariant &value, int decimals) {
  bool ok = false;
  const double v = value.toDouble(&ok);
  return ok && std::isfinite(v) ? QString::number(v, 'f', decimals) : QStringLiteral("–");
}

}  // namespace mbstudio::ui
