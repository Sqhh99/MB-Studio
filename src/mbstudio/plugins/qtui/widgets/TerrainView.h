// MB-Studio user interface - the interactive 3D view of a TerrainViewModel.
//
// Mouse: left drag orbits, right or middle drag (or Shift + left) pans, the
// wheel zooms, a double click fits the surface; with the measure or profile
// tool a click picks a point. Keys: 1 top, 2 front, 3 side, 5 orthographic
// or perspective, F fit, arrows rotate, + and - zoom, Escape clears points.
#pragma once

#include <QPointer>
#include <QWidget>
#include <QTimer>

namespace mbstudio::ui {

class TerrainViewModel;

class TerrainView : public QWidget {
  Q_OBJECT

 public:
  explicit TerrainView(QWidget *parent = nullptr);
  void setModel(TerrainViewModel *model);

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
  QPointer<TerrainViewModel> model_;
  QTimer settle_;
  bool interacting_ = false;
  bool dragging_ = false;
  bool moved_ = false;
  Qt::MouseButton button_ = Qt::NoButton;
  QPointF pressPos_, lastPos_;
};

}  // namespace mbstudio::ui
