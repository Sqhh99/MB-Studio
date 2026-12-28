// MB-Studio user interface - the small set of controls the whole interface
// is made of. They paint themselves with the tokens of Theme.h; anything
// that is not here (scroll bars, menus, line edits) is styled by the
// application style sheet.
#pragma once

#include <QAbstractButton>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPointer>
#include <QScrollArea>
#include <QSlider>
#include <QTimer>
#include <QVariantList>
#include <functional>

class QGridLayout;
class QHBoxLayout;
class QVBoxLayout;

namespace mbstudio::ui {

// ---------------------------------------------------------------- text

// A label with a typographic role of the style sheet: "heading", "title",
// "strong", "muted", "faint", "danger", "warning" or "" for body text.
QLabel *label(const QString &text, const char *role = "", QWidget *parent = nullptr);
// The same, wrapping over several lines.
QLabel *paragraph(const QString &text, const char *role = "muted", QWidget *parent = nullptr);

// One line of text that is shortened to the available width; the whole text
// is in the tool tip.
class ElidedLabel : public QWidget {
  Q_OBJECT
 public:
  explicit ElidedLabel(const QString &text = QString(), QWidget *parent = nullptr);
  void setText(const QString &text);
  QString text() const { return text_; }
  void setMode(Qt::TextElideMode mode);
  void setAlignment(Qt::Alignment alignment);
  void setTextFont(const QFont &font);
  // "", "muted" or "faint"
  void setTone(const char *tone);
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  QString text_;
  QByteArray tone_;
  Qt::TextElideMode mode_ = Qt::ElideRight;
  Qt::Alignment alignment_ = Qt::AlignLeft | Qt::AlignVCenter;
};

// An icon that is not a button; tone "", "danger", "warning" or "accent".
class Glyph : public QWidget {
  Q_OBJECT
 public:
  explicit Glyph(const QString &icon, int size = 16, QWidget *parent = nullptr);
  void setIconName(const QString &name);
  void setTone(const char *tone);

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  QString icon_;
  QByteArray tone_;
};

// The background of a widget: "surface" (documents) or "chrome" (panels).
void setRegion(QWidget *widget, const char *region);
QWidget *separator(Qt::Orientation orientation, QWidget *parent = nullptr);

// ------------------------------------------------------------- buttons

class Button : public QAbstractButton {
  Q_OBJECT
 public:
  enum Variant { Primary, Outline, Ghost };
  explicit Button(const QString &text, Variant variant = Outline, QWidget *parent = nullptr);
  void setIconName(const QString &name);
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return sizeHint(); }

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  Variant variant_;
  QString icon_;
};

// A square button with an icon; checkable ones are toggles.
class IconButton : public QAbstractButton {
  Q_OBJECT
 public:
  explicit IconButton(const QString &icon, const QString &tip, QWidget *parent = nullptr);
  void setIconName(const QString &name);
  QString iconName() const { return icon_; }
  void setExtent(int size, int iconSize = 16);
  QSize sizeHint() const override { return QSize(extent_, extent_); }
  QSize minimumSizeHint() const override { return sizeHint(); }

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  QString icon_;
  int extent_ = 28;
  int iconSize_ = 16;
};

// On/off setting with its text: the text on the left, the switch on the right.
class Switch : public QAbstractButton {
  Q_OBJECT
 public:
  explicit Switch(const QString &text, QWidget *parent = nullptr);
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;

 protected:
  void paintEvent(QPaintEvent *event) override;
  bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
};

// A choice of one of several values: shows the value, opens a menu. (It does
// not react to the wheel, so scrolling a panel never changes a setting.)
class Select : public QAbstractButton {
  Q_OBJECT
 public:
  explicit Select(QWidget *parent = nullptr);
  void setItems(const QStringList &items);
  const QStringList &items() const { return items_; }
  void setCurrentIndex(int index);
  int currentIndex() const { return current_; }
  void openMenu();
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return QSize(60, 28); }

 signals:
  // chosen by the user
  void activated(int index);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;

 private:
  QStringList items_;
  int current_ = -1;
};

// A few exclusive choices next to each other, with icons or texts.
class Segmented : public QWidget {
  Q_OBJECT
 public:
  explicit Segmented(QWidget *parent = nullptr);
  void addIcon(const QString &icon, const QString &tip);
  void addText(const QString &text);
  void setCurrentIndex(int index);
  int currentIndex() const { return current_; }

 signals:
  void activated(int index);

 private:
  void add(QAbstractButton *button);
  QHBoxLayout *layout_;
  QList<QAbstractButton *> buttons_;
  int current_ = -1;
};

// ------------------------------------------------------------- inputs

// A number in the C locale with its unit; Up and Down step it.
class NumberEdit : public QLineEdit {
  Q_OBJECT
 public:
  explicit NumberEdit(bool integer = false, QWidget *parent = nullptr);
  void setRange(double minimum, double maximum);
  void setUnit(const QString &unit);
  void setValue(double value);
  double value() const { return value_; }

 signals:
  void valueEdited(double value);

 protected:
  void keyPressEvent(QKeyEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;

 private:
  void commit();
  bool integer_;
  double minimum_, maximum_;
  double value_ = 0.0;
  QLabel *unit_;
};

// A file or folder: type it, or choose it with the button inside the field.
class PathEdit : public QWidget {
  Q_OBJECT
 public:
  enum Kind { File, Folder };
  PathEdit(Kind kind, const QString &title, QWidget *parent = nullptr);
  void setPath(const QString &path);
  QString path() const { return edit_->text().trimmed(); }
  QLineEdit *edit() const { return edit_; }

 signals:
  void pathEdited(const QString &path);

 private:
  QLineEdit *edit_;
};

// A search field with its icon.
class SearchEdit : public QWidget {
  Q_OBJECT
 public:
  explicit SearchEdit(const QString &placeholder, QWidget *parent = nullptr);
  QLineEdit *edit() const { return edit_; }

 protected:
  void paintEvent(QPaintEvent *event) override;
  bool eventFilter(QObject *object, QEvent *event) override;

 private:
  QLineEdit *edit_;
};

// A slider that leaves the wheel to the panel it is in.
class Slider : public QSlider {
  Q_OBJECT
 public:
  explicit Slider(QWidget *parent = nullptr);
  QSize sizeHint() const override { return QSize(120, 20); }

 protected:
  void paintEvent(QPaintEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;

 private:
  int valueAt(double x) const;
};

// A labelled slider for a real value; text formats the value ("×%1").
class SliderRow : public QWidget {
  Q_OBJECT
 public:
  SliderRow(const QString &label, double minimum, double maximum, double step, const QString &text, int decimals,
            QWidget *parent = nullptr);
  void setValue(double value);

 signals:
  void valueEdited(double value);  // while dragging
  void released(double value);     // when the change is complete

 private:
  void showValue(double value);
  double minimum_, step_;
  QString text_;
  int decimals_;
  QLabel *value_;
  Slider *slider_;
};

// ------------------------------------------------------ feedback, layout

class Spinner : public QWidget {
  Q_OBJECT
 public:
  explicit Spinner(int size = 16, QWidget *parent = nullptr);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void showEvent(QShowEvent *event) override;
  void hideEvent(QHideEvent *event) override;

 private:
  QTimer timer_;
  int angle_ = 0;
};

// The colour scale of a view with its two end values.
class ColorScale : public QWidget {
  Q_OBJECT
 public:
  explicit ColorScale(QWidget *parent = nullptr);
  // stops: [{position, color}] of the view models
  void setScale(const QVariantList &stops, const QString &low, const QString &high);
  QSize sizeHint() const override { return QSize(180, 34); }

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  QVariantList stops_;
  QString low_, high_;
};

// An empty view: what belongs here and the one action that fills it.
class EmptyState : public QWidget {
  Q_OBJECT
 public:
  explicit EmptyState(QWidget *parent = nullptr);
  void setContent(const QString &icon, const QString &title, const QString &message, const QString &action = QString());
  void setBusy(const QString &message);

 signals:
  void triggered();

 private:
  Glyph *icon_;
  Spinner *spinner_;
  QLabel *title_;
  QLabel *message_;
  Button *action_;
};

// Controls floating on a map or 3D view.
class FloatingBar : public QWidget {
  Q_OBJECT
 public:
  explicit FloatingBar(QWidget *parent = nullptr);
  void addWidget(QWidget *widget);
  void addSeparator();
  IconButton *addButton(const QString &icon, const QString &tip, std::function<void()> action);

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  QHBoxLayout *layout_;
};

// A line of text floating on a view (the value under the cursor); hidden
// while it is empty and transparent for the mouse.
class Readout : public QLabel {
  Q_OBJECT
 public:
  explicit Readout(QWidget *parent = nullptr);
  void setReadout(const QString &text);

 protected:
  void paintEvent(QPaintEvent *event) override;
};

// Name and value rows in two aligned columns.
class PropertyList : public QWidget {
  Q_OBJECT
 public:
  explicit PropertyList(QWidget *parent = nullptr);
  // An empty value hides the row.
  void set(const QString &name, const QString &value, bool mono = false);
  void clear();

 private:
  struct Row {
    QLabel *name;
    QLabel *value;
  };
  QGridLayout *grid_;
  QHash<QString, Row> rows_;
};

// A titled part of a panel that can be folded; the header takes widgets on
// its right side.
class Section : public QWidget {
  Q_OBJECT
 public:
  explicit Section(const QString &title, QWidget *parent = nullptr);
  void setCount(const QString &count);
  // Distance of the title from the left edge (to align it with list rows).
  void setInset(int inset);
  void addHeaderWidget(QWidget *widget);
  void addHeaderSpacing(int width);
  void addWidget(QWidget *widget, int stretch = 0);
  QVBoxLayout *body() const { return body_; }
  bool expanded() const { return expanded_; }
  void setExpanded(bool expanded);

 signals:
  void toggled(bool expanded);

 private:
  class Header;
  Header *header_;
  QWidget *content_;
  QVBoxLayout *body_;
  bool expanded_ = true;
};

// The name of what a panel shows, with its actions as icon buttons.
class TitleRow : public QWidget {
  Q_OBJECT
 public:
  explicit TitleRow(QWidget *parent = nullptr);
  void setTitle(const QString &title) { title_->setText(title); }
  IconButton *addButton(const QString &icon, const QString &tip, std::function<void()> action);

 private:
  ElidedLabel *title_;
};

// A label above its control.
QWidget *labelled(const QString &text, QWidget *control, QWidget *parent = nullptr);

// Exact commands or other program text, selectable and copyable.
class CodeBlock : public QWidget {
  Q_OBJECT
 public:
  explicit CodeBlock(QWidget *parent = nullptr);
  void setText(const QString &text);

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  QLabel *text_;
  QString plain_;
};

// Rounded popup menu; choices show a check mark next to the current one.
class Menu : public QMenu {
  Q_OBJECT
 public:
  explicit Menu(QWidget *parent = nullptr);
  explicit Menu(const QString &title, QWidget *parent = nullptr);
  QAction *add(const QString &text, std::function<void()> action, bool enabled = true);
  QAction *addChoice(const QString &text, bool checked, std::function<void()> action);

 private:
  void init();
};

// A vertically scrolling panel whose content follows its width.
class ScrollPanel : public QScrollArea {
  Q_OBJECT
 public:
  explicit ScrollPanel(QWidget *parent = nullptr);
  QVBoxLayout *body() const { return body_; }

 private:
  QVBoxLayout *body_;
};

// A short message over the documents that disappears by itself.
class Toast : public QWidget {
  Q_OBJECT
 public:
  explicit Toast(QWidget *parent);
  void showMessage(const QString &message);
  QString message() const { return message_; }

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  bool eventFilter(QObject *object, QEvent *event) override;

 private:
  void place();
  QString message_;
  QTimer timer_;
};

// Remove every widget and item of a layout.
void clearLayout(QLayout *layout);
// "–" for a missing or invalid number.
QString formatNumber(const QVariant &value, int decimals);

}  // namespace mbstudio::ui
