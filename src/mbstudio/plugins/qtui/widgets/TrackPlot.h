// MB-Studio user interface - plot of a navigation track (or any x/y polyline)
// with axes, drawn with QPainter.
#pragma once

#include <QPointF>
#include <QVariantList>
#include <QVector>
#include <QWidget>

namespace mbstudio::ui {

class TrackPlot : public QWidget {
  Q_OBJECT
 public:
  explicit TrackPlot(QWidget *parent = nullptr);

  // points: QPointF, or maps with x and y
  void setPoints(const QVariantList &points);
  int pointCount() const { return static_cast<int>(points_.size()); }
  // Geographic coordinates get the same scale in both directions.
  void setGeographic(bool value) { geographic_ = value; }
  void setInvertY(bool value) { invertY_ = value; }
  void setXLabel(const QString &text) { xLabel_ = text; }
  QSize sizeHint() const override { return QSize(420, 260); }

  // "Nice" axis tick values covering [lo, hi] (exposed for tests).
  static QVector<double> niceTicks(double lo, double hi, int maxTicks);

 protected:
  void paintEvent(QPaintEvent *event) override;

 private:
  QVector<QPointF> points_;
  bool geographic_ = true;
  bool invertY_ = false;
  QString xLabel_;
};

}  // namespace mbstudio::ui
