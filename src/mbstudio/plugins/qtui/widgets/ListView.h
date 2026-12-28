// MB-Studio user interface - the one list of the interface. A row function
// turns a model index into a Row (icon, title, details, badge, actions); the
// same list shows survey lines, products, jobs, the log, programs, formats,
// the history and the command palette, so they look and behave alike.
//
// Actions of a row are icon buttons at its right end; they appear with the
// mouse over the row (or always, when "pinned").
#pragma once

#include <QColor>
#include <QListView>
#include <QString>
#include <QTimer>
#include <QVector>
#include <functional>

namespace mbstudio::ui {

struct RowAction {
  int id = 0;
  QString icon;
  QString tip;
  bool pinned = false;
  QColor color;  // invalid: the default
};

struct Row {
  QString section;    // a heading is drawn above the first row of a section
  QString lead;       // short text in a fixed column on the left (time, number)
  int leadWidth = 0;
  QString icon;
  QColor iconColor;
  bool spinning = false;
  QString title;
  bool mono = false;  // the title is program text
  QColor titleColor;
  QString subtitle;   // a second line
  QColor subtitleColor;
  QString trailing;   // faint text on the right
  QString badge;
  QColor badgeColor;
  int indent = 0;
  bool selected = false;
  bool dim = false;
  QString tip;
  QVector<RowAction> actions;
};

class ListView : public QListView {
  Q_OBJECT
 public:
  using RowFunction = std::function<Row(const QModelIndex &)>;
  explicit ListView(QWidget *parent = nullptr);
  void setRowFunction(RowFunction function);
  Row row(const QModelIndex &index) const;
  // Text shown while the list is empty.
  void setPlaceholder(const QString &text);
  // Follow the current row with the keyboard: Up and Down emit picked().
  void setKeyboardPicks(bool picks) { keyboardPicks_ = picks; }
  // Rows are not highlighted under the mouse (a log).
  void setPassive(bool passive) { passive_ = passive; }
  // Height of all rows, for lists that are as high as their content.
  int contentHeight() const;
  // The rectangle of an action of a row in viewport coordinates (tests).
  QRect actionRect(const QModelIndex &index, int action) const;

 signals:
  // a click, or the keyboard moving to a row (see setKeyboardPicks)
  void picked(const QModelIndex &index, Qt::KeyboardModifiers modifiers);
  // a double click, or Return
  void opened(const QModelIndex &index);
  void menuRequested(const QModelIndex &index, const QPoint &globalPosition);
  void actionTriggered(const QModelIndex &index, int action);
  void selectAllRequested();
  void clearRequested();

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void contextMenuEvent(QContextMenuEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void leaveEvent(QEvent *event) override;
  bool event(QEvent *event) override;
  bool viewportEvent(QEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;

 private:
  class Delegate;
  friend class Delegate;
  int actionAt(const QModelIndex &index, const QPoint &pos) const;
  void hover(const QPoint &pos);

  RowFunction function_;
  QString placeholder_;
  bool keyboardPicks_ = false;
  bool passive_ = false;
  QPersistentModelIndex hovered_;
  int hoveredAction_ = -1;
  int pressedAction_ = -1;
  QTimer spin_;
  int angle_ = 0;
};

}  // namespace mbstudio::ui
