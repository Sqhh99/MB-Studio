// MB-Studio user interface - window chrome: the workbench draws its own title bar
// (application and project identity, the menus, the window buttons) and
// the system title bar is hidden.
//
// On Windows the window keeps its native frame styles and answers the
// window manager's hit test itself: the empty parts of the title bar are
// the caption (dragging, double click to maximise, Snap, the system menu
// with Alt+Space or a right click), the edges and corners resize, and the
// controls inside the title bar stay ordinary controls. Elsewhere the title
// bar asks the window system to move or resize the window
// (QWindow::startSystemMove / startSystemResize).
//
// The system title bar is the default; the title bar drawn by MB-Studio is
// opt-in with MBSTUDIO_CUSTOM_TITLEBAR=1 or the "ui/customTitleBar" setting
// (MBSTUDIO_NATIVE_TITLEBAR=1 always keeps the system title bar). Window
// geometry is saved per key and restored onto a screen that still exists.
#pragma once

#include <QObject>
#include <QPointer>
#include <QRect>
#include <QWidget>
#include <memory>

namespace mbstudio::ui {

class WindowChrome : public QObject {
  Q_OBJECT

 public:
  enum Hit { Client, Caption, Left, Right, Top, Bottom, TopLeft, TopRight, BottomLeft, BottomRight };
  Q_ENUM(Hit)

  explicit WindowChrome(QObject *parent = nullptr);
  ~WindowChrome() override;

  // The window must not have been shown yet.
  void setWindow(QWidget *window);
  void setTitleBar(QWidget *titleBar) { titleBar_ = titleBar; }
  // The application draws the title bar (false: the system title bar is used).
  bool active() const { return active_; }
  // The window system handles moving, resizing and Snap through hit testing.
  bool nativeFrame() const { return nativeFrame_; }
  bool maximized() const;
  bool windowActive() const;
  int resizeBorder() const { return 6; }

  void minimize();
  void toggleMaximize();
  void close();
  // Window geometry kept in the user settings under a key.
  void saveGeometry(const QString &key);
  // Restore it (or centre a default size on the primary screen) and show
  // the window; false when nothing usable was saved.
  bool restoreGeometry(const QString &key, int defaultWidth = 1440, int defaultHeight = 900);

  // What a window point (logical pixels) is: an edge or corner (resizing),
  // the caption (moving) or the client area. Pure function for tests.
  static Hit hitTest(const QPointF &pos, const QSizeF &size, double border, bool maximized, bool inTitleBar,
                     bool onControl);
  // Whether the widget at a point of the title bar takes mouse input (a button, a menu); such points must not move the window.
  static bool onControl(QWidget *titleBar, const QPoint &pos);
  // A rectangle moved onto the available area of the screens (restoring a
  // window after the monitor arrangement changed).
  static QRect fitToScreens(const QRect &rect, const QList<QRect> &screens, const QRect &primary);

 signals:
  void windowStateChanged();
  void windowActiveChanged();

 protected:
  // the window: its state and geometry; its title bar and edges where the
  // window system does no hit testing for us
  bool eventFilter(QObject *object, QEvent *event) override;

 private:
  class NativeFilter;
  void *hwnd_ = nullptr;  // the native window (Windows), once it exists
  void install();
  void trackGeometry();
  void updateCursor(Hit hit);
  Hit hitAt(const QPointF &pos) const;
  QPointer<QWidget> window_;
  QPointer<QWidget> titleBar_;
  bool active_ = false;
  bool nativeFrame_ = false;
  QRect normalGeometry_;
  std::unique_ptr<NativeFilter> filter_;
};

}  // namespace mbstudio::ui
