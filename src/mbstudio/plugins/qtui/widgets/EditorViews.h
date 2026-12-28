// MB-Studio user interface - the views of a SoundingEditorModel.
//
// PointCloudView: the soundings in 3D with the selection tools of the
// model. Left button: the active tool (navigate: orbit and pick a ping;
// rectangle, lasso, brush, point: select); right or middle button: pan;
// wheel: zoom. During a selection Shift adds to and Ctrl removes from the
// selection. Keys: Delete or F flags, U unflags, Escape clears the
// selection, Home fits, 1/2/3 standard views, 5 projection.
//
// PingView: the beams of the current ping across the track (depth down);
// a click flags or unflags a beam, the wheel steps through the pings.
#pragma once

#include <QPointer>
#include <QPolygonF>
#include <QWidget>
#include <QTimer>

namespace mbstudio::ui {

class SoundingEditorModel;

class PointCloudView : public QWidget {
  Q_OBJECT

 public:
  explicit PointCloudView(QWidget *parent = nullptr);
  void setModel(SoundingEditorModel *model);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
  void leaveEvent(QEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;

 private:
  void startInteraction();
  int gestureMode(Qt::KeyboardModifiers modifiers) const;
  QPointer<SoundingEditorModel> model_;
  QTimer settle_;
  bool interacting_ = false;
  bool dragging_ = false;
  bool moved_ = false;
  bool selecting_ = false;
  int savedMode_ = 0;
  Qt::MouseButton button_ = Qt::NoButton;
  QPointF pressPos_, lastPos_, cursor_;
  bool cursorInside_ = false;
  QPolygonF lasso_;
};

class PingView : public QWidget {
  Q_OBJECT

 public:
  explicit PingView(QWidget *parent = nullptr);
  void setModel(SoundingEditorModel *model);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;

 private:
  struct Axes {
    QRectF plot;
    double xmin = 0, xmax = 1, ymin = 0, ymax = 1;
    QPointF map(double x, double y) const;
  };
  Axes axes() const;
  QPointer<SoundingEditorModel> model_;
};

}  // namespace mbstudio::ui
