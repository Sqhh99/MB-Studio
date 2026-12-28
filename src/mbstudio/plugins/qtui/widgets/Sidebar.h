// MB-Studio user interface - the left side: the project, the views, the
// steps of the processing chain, the survey lines and the products.
#pragma once

#include <QWidget>

class QStandardItemModel;

namespace mbstudio::ui {

class AppController;
class IconButton;
class ListView;
class ProjectButton;
class ProjectViewModel;
class Section;

class Sidebar : public QWidget {
  Q_OBJECT
 public:
  explicit Sidebar(AppController *app, QWidget *parent = nullptr);
  // The product shown in the inspector ("": none).
  void setSelectedProduct(const QString &assetId);
  // The processing step shown in the inspector ("": none).
  void setActivePanel(const QString &kind);

 signals:
  void productSelected(const QString &assetId);
  void lineSelected();
  void panelRequested(const QString &kind);

 private:
  void refresh();
  void refreshLists();
  void projectMenu();
  void lineMenu(const QString &lineId, const QPoint &pos);
  void productMenu(const QString &assetId, const QPoint &pos);
  AppController *app_;
  ProjectViewModel *project_;
  ProjectButton *switcher_;
  QStandardItemModel *navModel_, *stepModel_;
  ListView *nav_, *steps_, *lines_, *products_;
  Section *stepSection_, *lineSection_, *productSection_;
  QString selectedProduct_, activePanel_;
};

}  // namespace mbstudio::ui
