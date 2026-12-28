// MB-Studio user interface - the right side: the settings of a processing
// step, or the properties of the active document and of what is selected.
#pragma once

#include <QHash>
#include <QPointer>
#include <QVariantMap>
#include <QWidget>

class QStackedWidget;
class QVBoxLayout;

namespace mbstudio::ui {

class AppController;
class Button;
class CodeBlock;
class ElidedLabel;
class IconButton;
class ProcessingViewModel;
class ScrollPanel;
class Section;

// The parameters of a step, made from the schema of the view model.
class ProcessingForm : public QWidget {
  Q_OBJECT
 public:
  explicit ProcessingForm(AppController *app, QWidget *parent = nullptr);

 signals:
  void closeRequested();

 private:
  struct Field {
    QVariantMap schema;
    QWidget *row = nullptr;
    QWidget *control = nullptr;
    QVariantList options;
  };
  void rebuild();
  void addField(const QVariantMap &schema);
  void refreshValues();
  void refreshPreview();
  void refreshSelection();
  AppController *app_;
  ProcessingViewModel *model_;
  ElidedLabel *title_;
  QWidget *lines_;
  ElidedLabel *linesText_;
  ScrollPanel *panel_;
  QVBoxLayout *fieldLayout_;
  QHash<QString, Field> fields_;
  Section *commands_;
  CodeBlock *preview_;
  QWidget *outputs_;
  QWidget *messages_;
  Button *run_;
};

class Inspector : public QWidget {
  Q_OBJECT
 public:
  explicit Inspector(AppController *app, QWidget *parent = nullptr);
  // The processing step to show; "": the properties.
  void setPanel(const QString &kind);
  void setProduct(const QString &assetId);
  // There is something to show (else the main window hides the inspector).
  bool hasContent() const;

 signals:
  void panelRequested(const QString &kind);
  void panelClosed();
  void contentChanged();

 private:
  void schedule();
  void rebuild();
  void addProduct(QVBoxLayout *body);
  void addLine(QVBoxLayout *body);
  void addProject(QVBoxLayout *body);
  AppController *app_;
  QStackedWidget *stack_;
  ProcessingForm *form_;
  ScrollPanel *properties_;
  QPointer<QWidget> documentWidget_;
  QPointer<QObject> document_;
  QString documentArgument_;
  bool picked_ = false;  // a selection was made while this document is shown
  QString panel_, product_;
  bool scheduled_ = false;
};

}  // namespace mbstudio::ui
