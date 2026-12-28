#include "Dialogs.h"

#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <algorithm>

#include "Controls.h"
#include "Theme.h"
#include "viewmodels/AppController.h"
#include "viewmodels/JobListModel.h"
#include "viewmodels/ProjectViewModel.h"

namespace mbstudio::ui {

Dialog::Dialog(const QString &title, int width, QWidget *parent) : QDialog(parent) {
  setWindowTitle(title);
  setAttribute(Qt::WA_DeleteOnClose, true);
  setModal(true);
  setFixedWidth(width);
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(20, 18, 20, 18);
  layout->setSpacing(18);
  body_ = new QVBoxLayout;
  body_->setSpacing(12);
  layout->addLayout(body_, 1);
  buttons_ = new QHBoxLayout;
  buttons_->setSpacing(8);
  buttons_->addStretch(1);
  layout->addLayout(buttons_);
}

Button *Dialog::addButton(const QString &text, bool primary, std::function<void()> action) {
  auto *button = new Button(text, primary ? Button::Primary : Button::Outline, this);
  connect(button, &QAbstractButton::clicked, this, [action = std::move(action)]() { action(); });
  // the primary one is last, whatever the order of adding
  buttons_->insertWidget(primary ? buttons_->count() : 1, button);
  return button;
}

// Create a project: its name and folder, optionally with a folder of data.
class NewProjectDialog : public Dialog {
  Q_OBJECT
 public:
  NewProjectDialog(AppController *app, QWidget *parent) : Dialog(tr("New project"), 520, parent), app_(app) {
    setObjectName(QStringLiteral("newProjectDialog"));
    name_ = new QLineEdit(tr("Survey"), this);
    name_->setObjectName(QStringLiteral("projectName"));
    body()->addWidget(labelled(tr("Name"), name_, this));
    folder_ = new PathEdit(PathEdit::Folder, tr("Folder for the project"), this);
    folder_->setObjectName(QStringLiteral("projectFolder"));
    folder_->edit()->setPlaceholderText(tr("Choose a folder"));
    // next to the last project, otherwise in the documents
    QString place = app->uiValue(QStringLiteral("projectParent")).toString();
    for (const auto fallback : {QStandardPaths::DocumentsLocation, QStandardPaths::HomeLocation})
      if (place.isEmpty() || !QDir(place).exists())
        place = QStandardPaths::writableLocation(fallback);
    folder_->setPath(QDir::toNativeSeparators(place));
    body()->addWidget(labelled(tr("Create in"), folder_, this));
    result_ = paragraph(QString(), "faint", this);
    result_->setTextInteractionFlags(Qt::NoTextInteraction);
    body()->addWidget(result_);
    data_ = new PathEdit(PathEdit::Folder, tr("Folder with survey data"), this);
    data_->edit()->setPlaceholderText(tr("A folder with .all, .kmall, .s7k, .gsf, … files"));
    body()->addWidget(labelled(tr("Survey data (optional)"), data_, this));
    body()->addWidget(paragraph(tr("The data files stay where they are; the project references them. MB-System cannot read "
                                   "datalists with spaces in the path between the project and the data."),
                                "faint", this));
    create_ = addButton(tr("Create"), true, [this]() { create(); });
    create_->setObjectName(QStringLiteral("createProject"));
    addButton(tr("Cancel"), false, [this]() { reject(); });
    connect(name_, &QLineEdit::textChanged, this, &NewProjectDialog::refresh);
    connect(folder_->edit(), &QLineEdit::textChanged, this, &NewProjectDialog::refresh);
    for (QLineEdit *edit : {name_, folder_->edit(), data_->edit()})
      connect(edit, &QLineEdit::returnPressed, this, &NewProjectDialog::create);
    name_->selectAll();
    name_->setFocus();
    refresh();
  }

 private:
  QString target() const {
    return folder_->path().isEmpty() || name_->text().trimmed().isEmpty()
               ? QString()
               : QDir::cleanPath(folder_->path() + QLatin1Char('/') + name_->text().trimmed());
  }

  void refresh() {
    const QString path = target();
    result_->setText(path.isEmpty() ? QString() : tr("The project folder will be %1").arg(QDir::toNativeSeparators(path)));
    result_->setVisible(!path.isEmpty());
    create_->setEnabled(!path.isEmpty());
  }

  void create() {
    const QString path = target();
    if (path.isEmpty())
      return;
    // a failure is reported by the project (notify); the dialog stays open
    if (!app_->projectModel()->createProject(path, name_->text().trimmed()))
      return;
    app_->setUiValue(QStringLiteral("projectParent"), folder_->path());
    app_->openWorkspace(QStringLiteral("map"));
    if (!data_->path().isEmpty())
      app_->projectModel()->addData({data_->path()});
    accept();
  }

  AppController *app_;
  QLineEdit *name_;
  PathEdit *folder_, *data_;
  QLabel *result_;
  Button *create_;
};

class AboutDialog : public Dialog {
  Q_OBJECT
 public:
  AboutDialog(AppController *app, QWidget *parent) : Dialog(tr("About MB-Studio"), 420, parent) {
    setObjectName(QStringLiteral("aboutDialog"));
    auto *row = new QHBoxLayout;
    row->setSpacing(16);
    auto *logo = new QLabel(this);
    QPixmap image(QStringLiteral(":/mbstudio/images/mbstudio.png"));
    image = image.scaled(QSize(56, 56) * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    image.setDevicePixelRatio(devicePixelRatioF());
    logo->setPixmap(image);
    row->addWidget(logo, 0, Qt::AlignTop);
    auto *text = new QVBoxLayout;
    text->setSpacing(3);
    text->addWidget(label(QStringLiteral("MB-Studio %1").arg(app->version()), "title", this));
    text->addWidget(label(tr("MB-System %1").arg(app->mbsystemVersion()), "muted", this));
    text->addWidget(label(app->platformName(), "faint", this));
    row->addLayout(text, 1);
    body()->addLayout(row);
    body()->addWidget(paragraph(tr("Processing and visualisation of swath sonar and seafloor mapping data with MB-System. "
                                   "Free software under the GNU General Public License version 3."),
                                "muted", this));
    body()->addWidget(paragraph(tr("Icons: Lucide (lucide.dev), ISC license."), "faint", this));
    addButton(tr("Close"), true, [this]() { accept(); });
  }
};

class JobLogDialog : public Dialog {
  Q_OBJECT
 public:
  JobLogDialog(AppController *app, qint64 id, QWidget *parent) : Dialog(tr("Job log"), 860, parent) {
    setObjectName(QStringLiteral("jobLogDialog"));
    const QVariantMap job = app->jobModel()->job(id);
    const QString path = job.value(QStringLiteral("logPath")).toString();
    const QString commands = job.value(QStringLiteral("commands")).toString();
    const QString error = job.value(QStringLiteral("error")).toString();
    if (parent != nullptr)
      setFixedWidth(std::min(860, std::max(480, parent->width() - 80)));
    body()->addWidget(label(job.value(QStringLiteral("title")).toString(), "title", this));
    if (!error.isEmpty())
      body()->addWidget(paragraph(error, "danger", this));
    if (!commands.isEmpty()) {
      auto *code = new CodeBlock(this);
      code->setText(commands);
      body()->addWidget(code);
    }
    const QString log = app->jobModel()->log(id);
    auto *text = new QPlainTextEdit(log, this);
    text->setProperty("code", true);
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    text->setFont(Theme::mono(12));
    text->setMinimumHeight(parent != nullptr ? std::clamp(parent->height() / 2, 200, 420) : 360);
    text->moveCursor(QTextCursor::End);
    body()->addWidget(text, 1);
    addButton(tr("Close"), true, [this]() { accept(); });
    addButton(tr("Open log file"), false, [app, path]() { app->openPath(path); })->setEnabled(!path.isEmpty());
    addButton(tr("Copy"), false, [app, log]() { app->copyToClipboard(log); });
  }
};

class UnsavedDialog : public Dialog {
  Q_OBJECT
 public:
  UnsavedDialog(std::function<void()> discard, QWidget *parent) : Dialog(tr("Unsaved sounding edits"), 400, parent) {
    setObjectName(QStringLiteral("unsavedDialog"));
    body()->addWidget(paragraph(tr("The sounding editor has edits that are not saved. Close MB-Studio and discard them?"),
                                "", this));
    addButton(tr("Cancel"), true, [this]() { reject(); });
    addButton(tr("Discard"), false, [this, discard = std::move(discard)]() {
      accept();
      discard();
    })->setObjectName(QStringLiteral("discardEdits"));
  }
};

Dialog *newProjectDialog(AppController *app, QWidget *parent) { return new NewProjectDialog(app, parent); }
Dialog *aboutDialog(AppController *app, QWidget *parent) { return new AboutDialog(app, parent); }
Dialog *jobLogDialog(AppController *app, qint64 jobId, QWidget *parent) { return new JobLogDialog(app, jobId, parent); }
Dialog *unsavedDialog(std::function<void()> discard, QWidget *parent) { return new UnsavedDialog(std::move(discard), parent); }

}  // namespace mbstudio::ui

#include "Dialogs.moc"
