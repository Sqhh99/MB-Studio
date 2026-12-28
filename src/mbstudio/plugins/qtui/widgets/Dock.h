// MB-Studio user interface - what runs in the background: the jobs and the
// log below the documents, and the status bar.
#pragma once

#include <QWidget>

class QStackedWidget;

namespace mbstudio::ui {

class AppController;
class Button;
class ElidedLabel;
class IconButton;
class ListView;
class Segmented;
class Spinner;

class BottomDock : public QWidget {
  Q_OBJECT
 public:
  enum Tab { Jobs, Log };
  explicit BottomDock(AppController *app, QWidget *parent = nullptr);
  void showTab(int tab);
  int tab() const;

 signals:
  void closeRequested();
  void jobLogRequested(qint64 jobId);

 private:
  void refresh();
  AppController *app_;
  Segmented *tabs_;
  QStackedWidget *stack_;
  ListView *jobs_, *log_;
  Button *clearJobs_;
  IconButton *copyLog_, *clearLog_;
};

// What runs, what is selected and in which coordinates the active document
// is; failures and warnings only when there are some.
class StatusBar : public QWidget {
  Q_OBJECT
 public:
  explicit StatusBar(AppController *app, QWidget *parent = nullptr);

 signals:
  void jobsRequested();
  void logRequested();

 private slots:
  void refresh();

 private:
  AppController *app_;
  Spinner *spinner_;
  Button *activity_, *failed_, *warnings_;
  ElidedLabel *selection_, *version_;
};

}  // namespace mbstudio::ui
