// MB-Studio user interface - the dialogs: new project, about, the log of a
// job, and the question before unsaved edits are dropped.
#pragma once

#include <QDialog>
#include <functional>

class QHBoxLayout;
class QVBoxLayout;

namespace mbstudio::ui {

class AppController;
class Button;

// Content above a row of buttons; the first added button is the default one
// and stands at the right end.
class Dialog : public QDialog {
  Q_OBJECT
 public:
  Dialog(const QString &title, int width, QWidget *parent);
  QVBoxLayout *body() const { return body_; }
  Button *addButton(const QString &text, bool primary, std::function<void()> action);

 private:
  QVBoxLayout *body_;
  QHBoxLayout *buttons_;
};

Dialog *newProjectDialog(AppController *app, QWidget *parent);
Dialog *aboutDialog(AppController *app, QWidget *parent);
Dialog *jobLogDialog(AppController *app, qint64 jobId, QWidget *parent);
Dialog *unsavedDialog(std::function<void()> discard, QWidget *parent);

}  // namespace mbstudio::ui
