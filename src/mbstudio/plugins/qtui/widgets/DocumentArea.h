// MB-Studio user interface - the central area: the open documents of the
// workspace model in tabs, in one group or in two groups side by side.
//
// The model decides which tabs there are, which one is shown in each group
// and which one is active; this widget follows it. The page of a tab is made
// when the tab is shown for the first time and moves with it between groups.
#pragma once

#include <QHash>
#include <QPointer>
#include <QWidget>

class QSplitter;
class QStackedWidget;

namespace mbstudio::ui {

class AppController;
class IconButton;
class WorkspaceModel;

// The tabs of one group.
class TabStrip : public QWidget {
  Q_OBJECT
 public:
  TabStrip(AppController *app, int group, QWidget *parent = nullptr);
  void refresh();
  // The rectangle of a tab, or of its close button (tests).
  QRect tabRect(int index) const;
  QRect closeRect(int index) const;
  QSize sizeHint() const override { return QSize(200, 36); }
  QSize minimumSizeHint() const override { return QSize(60, 36); }

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void leaveEvent(QEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
  void contextMenuEvent(QContextMenuEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;
  bool event(QEvent *event) override;

 private:
  struct Tab {
    int index;
    QString title, icon;
    QRect rect;
    bool shown, current;
  };
  void layoutTabs();
  int tabAt(const QPoint &pos) const;
  AppController *app_;
  WorkspaceModel *model_;
  int group_;
  QVector<Tab> tabs_;
  int offset_ = 0;
  int content_ = 0;
  int hovered_ = -1;
  bool closeHovered_ = false;
  int pressed_ = -1;
};

class DocumentArea : public QWidget {
  Q_OBJECT
 public:
  explicit DocumentArea(AppController *app, QWidget *parent = nullptr);
  TabStrip *tabs(int group) const { return groups_[group].tabs; }

 protected:
  bool eventFilter(QObject *object, QEvent *event) override;

 private:
  struct Group {
    QWidget *widget;
    TabStrip *tabs;
    IconButton *split;
    QStackedWidget *stack;
  };
  struct Page {
    QPointer<QWidget> widget;
    QPointer<QObject> document;
  };
  void schedule();
  void sync();
  AppController *app_;
  WorkspaceModel *model_;
  QSplitter *splitter_;
  Group groups_[2];
  QHash<int, Page> pages_;
  bool scheduled_ = false;
};

}  // namespace mbstudio::ui
