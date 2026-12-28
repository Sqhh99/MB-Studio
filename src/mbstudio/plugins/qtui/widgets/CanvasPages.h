// MB-Studio user interface - what the map, grid, 3D, editor and figure pages
// have in common: a view that fills the page, with the tools (top right),
// the value under the cursor (bottom left), a note (top left) and the colour
// scale (bottom right) floating on it, and an empty state in its place while
// there is nothing to show.
#pragma once

#include <QImage>
#include <QPointer>
#include <QWidget>

#include "Controls.h"

namespace mbstudio::ui {

class GridViewModel;

class CanvasPage : public QWidget {
  Q_OBJECT
 public:
  explicit CanvasPage(QWidget *parent = nullptr);

 protected:
  void setView(QWidget *view);
  // Show the view with its overlays, or the empty state.
  void setReady(bool ready);
  void setBusy(bool busy);
  void resizeEvent(QResizeEvent *event) override;
  bool eventFilter(QObject *object, QEvent *event) override;

  QWidget *view_ = nullptr;
  FloatingBar *bar_;
  Readout *readout_;
  Readout *note_;
  ColorScale *scale_;
  EmptyState *empty_;
  Spinner *spinner_;
  bool hasScale_ = false;

 private:
  void place();
  bool ready_ = false;
};

// A grid image with zoom and pan (kept in the document).
class GridCanvas : public QWidget {
  Q_OBJECT
 public:
  explicit GridCanvas(GridViewModel *grid, QWidget *parent = nullptr);
  void fitView();

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
  void leaveEvent(QEvent *event) override;

 private:
  QRectF imageRect() const;
  QPointer<GridViewModel> grid_;
  QPointF last_;
};

// The picture of a figure with zoom and pan.
class FigureCanvas : public QWidget {
  Q_OBJECT
 public:
  explicit FigureCanvas(QWidget *parent = nullptr);
  void setImage(const QImage &image);
  bool isNull() const { return image_.isNull(); }
  void fitView();
  void zoomBy(double factor, const QPointF &fixed);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;

 private:
  QImage image_;
  double zoom_ = 1.0;
  QPointF pan_, last_;
};

}  // namespace mbstudio::ui
