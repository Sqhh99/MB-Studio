// MB-Studio user interface - the project map: grid layers placed by their
// geographic bounds, the navigation tracks of all survey lines (selected ones
// highlighted), graticule and scale bar, with pan, zoom, picking of lines and
// a cursor readout. Drawn with QPainter from the data of a ProjectViewModel.
#pragma once

#include <QColor>
#include <QPointF>
#include <QPointer>
#include <QWidget>
#include <QVariantMap>

#include "viewmodels/ProjectViewModel.h"

namespace mbstudio::ui {

class MapView : public QWidget {
  Q_OBJECT

 public:
  explicit MapView(QWidget *parent = nullptr);

  void setProject(ProjectViewModel *project);
  bool showTracks() const { return showTracks_; }
  void setShowTracks(bool value);
  bool showLayers() const { return showLayers_; }
  void setShowLayers(bool value);
  bool hasContent() const;
  bool cursorInside() const { return cursorInside_; }
  double cursorLon() const { return cursorLon_; }
  double cursorLat() const { return cursorLat_; }
  QVariantMap cursorValue() const { return cursorValue_; }
  QString hoverLine() const { return hoverLine_; }

  void fitAll();
  void zoomBy(double factor);
  // Graticule spacing for a span (exposed for tests).
  static double niceStep(double span, int maxLines);

 signals:
  void contentChanged();
  void cursorChanged();
  // a click on a track (id empty for a click elsewhere); modifiers: Qt::KeyboardModifiers
  void lineClicked(const QString &id, int modifiers);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
  void leaveEvent(QEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;

 private:
  QPointF toScreen(double lon, double lat) const;
  QPointF toGeo(const QPointF &p) const;
  bool contentBounds(double &w, double &e, double &s, double &n) const;
  QString pick(const QPointF &p, double tolerance) const;
  void onProjectChanged();
  void updateCursor(const QPointF &p);
  QPointer<ProjectViewModel> project_;
  bool showTracks_ = true;
  bool showLayers_ = true;
  double centerLon_ = 0.0, centerLat_ = 0.0;
  double ppd_ = 0.0;  // pixels per degree of latitude; 0: not yet fitted
  bool userMoved_ = false;
  QPointF pressPos_;
  QPointF lastPos_;
  bool dragging_ = false;
  bool cursorInside_ = false;
  double cursorLon_ = 0.0, cursorLat_ = 0.0;
  QVariantMap cursorValue_;
  QString hoverLine_;
  QString hoverId_;
  bool hadContent_ = false;
};

}  // namespace mbstudio::ui
