// MB-Studio user interface - the design tokens (colours, type sizes, radii),
// the application style sheet made from them, and the icons.
//
// The look is that of a quiet productivity tool: neutral greys, one-pixel
// borders instead of filled panels, one accent colour that marks what is
// selected or running, and colour otherwise only where it carries meaning
// (states, data). Widgets read the tokens when they paint, so a theme change
// needs no rebuilding of the window.
//
// Icons: Lucide (https://lucide.dev, ISC license, see icons/LICENSE), kept as
// SVG resources and drawn in the colour of the text next to them.
#pragma once

#include <QColor>
#include <QFont>
#include <QObject>
#include <QPixmap>
#include <QString>

class QApplication;
class QPainter;

namespace mbstudio::ui {

struct Colors {
  bool dark = true;
  QColor canvas;        // behind maps, grids and 3D views
  QColor base;          // documents, inputs
  QColor chrome;        // header, sidebar, inspector, status bar
  QColor popover;       // menus, dialogs, floating bars
  QColor border;        // separators
  QColor borderStrong;  // outlines of controls
  QColor hover;
  QColor active;        // selected rows, pressed buttons
  QColor text, muted, faint;
  QColor accent, accentSoft;
  QColor primary, primaryText;  // the one main action of a view
  QColor success, warning, danger;
};

class Theme : public QObject {
  Q_OBJECT
 public:
  static Theme &instance();
  static const Colors &colors() { return instance().colors_; }

  // Style, fonts and colours of the application; call once before the
  // first window is created.
  static void install(QApplication &app);
  void setDark(bool dark);

  // sizes in logical pixels
  static constexpr int kRadius = 6;
  static constexpr int kControl = 28;  // height of buttons and inputs
  static constexpr int kRow = 28;      // height of a list row

  static QFont font(int pixels = 13, int weight = QFont::Normal);
  static QFont mono(int pixels = 12);

  // meaning of states
  static QColor jobState(const QString &state);
  static QString jobStateIcon(const QString &state);
  static QColor logLevel(const QString &level);
  static QColor lineState(const QString &status, bool missing);
  static QString lineStateIcon(const QString &status, bool missing);
  static QColor productState(const QString &status);

 signals:
  void changed();

 private:
  Theme();
  QString styleSheet() const;
  void apply();
  Colors colors_;
};

namespace icons {

// The Lucide name of an icon named in a contribution ("terrain", "cube", ...);
// a Lucide name is returned unchanged.
QString resolve(const QString &name);
QPixmap pixmap(const QString &name, int size, const QColor &color, qreal devicePixelRatio);
void paint(QPainter *painter, const QRectF &rect, const QString &name, const QColor &color, qreal rotation = 0.0);

}  // namespace icons

}  // namespace mbstudio::ui
