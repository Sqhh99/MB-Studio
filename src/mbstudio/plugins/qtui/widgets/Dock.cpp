#include "Dock.h"

#include <QHBoxLayout>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "Controls.h"
#include "ListView.h"
#include "Theme.h"
#include "viewmodels/AppController.h"
#include "viewmodels/GridViewModel.h"
#include "viewmodels/JobListModel.h"
#include "viewmodels/LogModel.h"
#include "viewmodels/ProjectViewModel.h"
#include "viewmodels/SoundingEditorModel.h"
#include "viewmodels/SwathViewModel.h"
#include "viewmodels/TerrainViewModel.h"
#include "viewmodels/ToolsViewModel.h"
#include "viewmodels/WorkspaceModel.h"

namespace mbstudio::ui {

namespace {
enum JobAction { kCancel, kRetry, kLog, kFolder };
}

BottomDock::BottomDock(AppController *app, QWidget *parent) : QWidget(parent), app_(app) {
  setRegion(this, "surface");
  setMinimumHeight(90);
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  auto *header = new QHBoxLayout;
  header->setContentsMargins(8, 4, 6, 4);
  header->setSpacing(1);
  tabs_ = new Segmented(this);
  tabs_->setObjectName(QStringLiteral("bottomTabs"));
  tabs_->addText(tr("Jobs"));
  tabs_->addText(tr("Log"));
  header->addWidget(tabs_);
  header->addStretch(1);
  clearJobs_ = new Button(tr("Clear finished"), Button::Ghost, this);
  copyLog_ = new IconButton(QStringLiteral("copy"), tr("Copy log"), this);
  clearLog_ = new IconButton(QStringLiteral("trash-2"), tr("Clear log"), this);
  auto *hide = new IconButton(QStringLiteral("x"), tr("Hide"), this);
  for (IconButton *b : {copyLog_, clearLog_, hide})
    b->setExtent(26, 15);
  header->addWidget(clearJobs_);
  header->addWidget(copyLog_);
  header->addWidget(clearLog_);
  header->addWidget(hide);
  layout->addLayout(header);
  stack_ = new QStackedWidget(this);
  layout->addWidget(stack_, 1);

  jobs_ = new ListView(stack_);
  jobs_->setObjectName(QStringLiteral("jobList"));
  jobs_->setPlaceholder(tr("Processing runs in the background. Jobs, their progress and their logs appear here."));
  jobs_->setRowFunction([](const QModelIndex &i) {
    const Colors &c = Theme::colors();
    const QString state = i.data(JobListModel::StateRole).toString();
    const bool running = state == QLatin1String("running"), queued = state == QLatin1String("queued");
    const qint64 blocked = i.data(JobListModel::BlockedByRole).toLongLong();
    const QString last = i.data(JobListModel::LastLineRole).toString();
    Row row;
    row.icon = Theme::jobStateIcon(state);
    row.iconColor = Theme::jobState(state);
    row.spinning = running;
    row.title = i.data(JobListModel::TitleRole).toString();
    row.trailing = i.data(JobListModel::ElapsedRole).toString();
    if (state == QLatin1String("failed")) {
      row.subtitle = i.data(JobListModel::ErrorRole).toString();
      row.subtitleColor = c.danger;
    } else if (queued) {
      row.subtitle = blocked > 0 ? tr("Waiting for job %1 (it uses the same survey lines or files)").arg(blocked)
                                 : tr("Waiting for a free worker");
    } else if (running) {
      row.subtitle = tr("Step %1 of %2: %3")
                         .arg(i.data(JobListModel::StepRole).toInt())
                         .arg(i.data(JobListModel::StepCountRole).toInt())
                         .arg(i.data(JobListModel::StepTitleRole).toString());
      if (!last.isEmpty())
        row.subtitle += QStringLiteral("  ·  ") + last;
    } else {
      row.subtitle = state == QLatin1String("cancelled") ? tr("Cancelled") : tr("Completed");
    }
    row.tip = row.title + QLatin1Char('\n') + row.subtitle;
    if (running || queued)
      row.actions.push_back({kCancel, QStringLiteral("x"), tr("Cancel"), true, QColor()});
    if (i.data(JobListModel::CanRetryRole).toBool())
      row.actions.push_back({kRetry, QStringLiteral("refresh-cw"), tr("Run again"), state == QLatin1String("failed"), QColor()});
    row.actions.push_back({kLog, QStringLiteral("file-text"), tr("Log and commands"), false, QColor()});
    row.actions.push_back({kFolder, QStringLiteral("folder-open"), tr("Show the job folder"), false, QColor()});
    return row;
  });
  JobListModel *model = app->jobModel();
  jobs_->setModel(model);
  connect(jobs_, &ListView::actionTriggered, this, [this, model](const QModelIndex &i, int action) {
    const qint64 id = i.data(JobListModel::IdRole).toLongLong();
    switch (action) {
      case kCancel: model->cancel(id); break;
      case kRetry: model->retry(id); break;
      case kFolder: app_->showInFolder(i.data(JobListModel::LogPathRole).toString()); break;
      default: emit jobLogRequested(id); break;
    }
  });
  connect(jobs_, &ListView::opened, this,
          [this](const QModelIndex &i) { emit jobLogRequested(i.data(JobListModel::IdRole).toLongLong()); });

  log_ = new ListView(stack_);
  log_->setObjectName(QStringLiteral("logList"));
  log_->setPassive(true);
  log_->setPlaceholder(tr("The log is empty."));
  log_->setRowFunction([](const QModelIndex &i) {
    Row row;
    row.lead = i.data(LogModel::TimeRole).toString();
    row.leadWidth = 62;
    const QString level = i.data(LogModel::LevelRole).toString();
    row.icon = level == QLatin1String("error")     ? QStringLiteral("circle-x")
               : level == QLatin1String("warning") ? QStringLiteral("triangle-alert")
                                                   : QStringLiteral("info");
    row.iconColor = Theme::logLevel(level);
    row.title = i.data(LogModel::MessageRole).toString();
    row.trailing = i.data(LogModel::SourceRole).toString();
    row.tip = row.title;
    return row;
  });
  log_->setModel(app->logModel());
  // follow the log while its end is in view
  connect(app->logModel(), &QAbstractItemModel::rowsAboutToBeInserted, this, [this]() {
    const QScrollBar *bar = log_->verticalScrollBar();
    if (bar->value() >= bar->maximum() - 4)
      QTimer::singleShot(0, log_, &QAbstractItemView::scrollToBottom);
  });
  stack_->addWidget(jobs_);
  stack_->addWidget(log_);

  connect(tabs_, &Segmented::activated, this, &BottomDock::showTab);
  connect(hide, &QAbstractButton::clicked, this, &BottomDock::closeRequested);
  connect(clearJobs_, &QAbstractButton::clicked, model, &JobListModel::clearFinished);
  connect(copyLog_, &QAbstractButton::clicked, this, [this]() { app_->copyToClipboard(app_->logModel()->text()); });
  connect(clearLog_, &QAbstractButton::clicked, app->logModel(), &LogModel::clear);
  connect(model, &JobListModel::countChanged, this, &BottomDock::refresh);
  connect(model, &QAbstractItemModel::dataChanged, this, &BottomDock::refresh);
  showTab(Jobs);
}

void BottomDock::showTab(int tab) {
  tabs_->setCurrentIndex(tab);
  stack_->setCurrentIndex(tab);
  if (tab == Log)
    log_->scrollToBottom();
  refresh();
}

int BottomDock::tab() const { return stack_->currentIndex(); }

void BottomDock::refresh() {
  const JobListModel *model = app_->jobModel();
  const bool jobs = tab() == Jobs;
  clearJobs_->setVisible(jobs && model->count() > model->activeCount());
  copyLog_->setVisible(!jobs);
  clearLog_->setVisible(!jobs);
}

// ---------------------------------------------------------------------------

StatusBar::StatusBar(AppController *app, QWidget *parent) : QWidget(parent), app_(app) {
  setRegion(this, "chrome");
  setFixedHeight(26);
  auto *layout = new QHBoxLayout(this);
  layout->setContentsMargins(12, 0, 6, 0);
  layout->setSpacing(6);
  const auto button = [this](const QString &name) {
    auto *b = new Button(QString(), Button::Ghost, this);
    b->setObjectName(name);
    b->setFont(Theme::font(12));
    b->setFixedHeight(20);
    b->setFocusPolicy(Qt::NoFocus);
    return b;
  };
  const auto text = [this](const QString &name) {
    auto *l = new ElidedLabel(QString(), this);
    l->setObjectName(name);
    l->setTextFont(Theme::font(12));
    l->setTone("muted");
    return l;
  };
  spinner_ = new Spinner(13, this);
  activity_ = button(QStringLiteral("statusActivity"));
  selection_ = text(QStringLiteral("statusSelection"));
  version_ = text(QStringLiteral("statusVersion"));
  version_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  failed_ = button(QStringLiteral("statusFailed"));
  failed_->setIconName(QStringLiteral("circle-x"));
  warnings_ = button(QStringLiteral("statusWarnings"));
  warnings_->setIconName(QStringLiteral("triangle-alert"));
  layout->addWidget(spinner_);
  layout->addWidget(activity_);
  layout->addWidget(selection_, 1);
  layout->addWidget(version_, 1);
  layout->addWidget(failed_);
  layout->addWidget(warnings_);
  connect(activity_, &QAbstractButton::clicked, this, &StatusBar::jobsRequested);
  connect(failed_, &QAbstractButton::clicked, this, &StatusBar::jobsRequested);
  connect(warnings_, &QAbstractButton::clicked, this, &StatusBar::logRequested);

  connect(app->jobModel(), &JobListModel::countChanged, this, &StatusBar::refresh);
  connect(app->jobModel(), &QAbstractItemModel::dataChanged, this, &StatusBar::refresh);
  connect(app->toolsModel(), &ToolsViewModel::runningChanged, this, &StatusBar::refresh);
  connect(app->logModel(), &LogModel::countChanged, this, &StatusBar::refresh);
  connect(app->projectModel(), &ProjectViewModel::projectChanged, this, &StatusBar::refresh);
  connect(app->projectModel(), &ProjectViewModel::linesChanged, this, &StatusBar::refresh);
  connect(app->projectModel(), &ProjectViewModel::selectionChanged, this, &StatusBar::refresh);
  connect(app->projectModel(), &ProjectViewModel::mapChanged, this, &StatusBar::refresh);
  // the active document, and its signals while it is active
  const auto follow = [this]() {
    static const char *const signals_[] = {SIGNAL(stateChanged()), SIGNAL(countsChanged()), SIGNAL(selectionChanged()),
                                           SIGNAL(versionChanged())};
    if (QObject *document = app_->workspaceModel()->currentDocument())
      for (const char *s : signals_)
        if (document->metaObject()->indexOfSignal(QMetaObject::normalizedSignature(s + 1)) >= 0)
          connect(document, s, this, SLOT(refresh()), Qt::UniqueConnection);
    refresh();
  };
  connect(app->workspaceModel(), &WorkspaceModel::currentChanged, this, follow);
  follow();
}

void StatusBar::refresh() {
  const JobListModel *jobs = app_->jobModel();
  const ProjectViewModel *project = app_->projectModel();
  QString activity = jobs->activity();
  if (activity.isEmpty() && app_->toolsModel()->running())
    activity = tr("Running %1…").arg(app_->toolsModel()->current().value(QStringLiteral("name")).toString());
  if (activity.isEmpty() && project->mapBusy())
    activity = tr("Reading the navigation…");
  spinner_->setVisible(!activity.isEmpty());
  activity_->setVisible(!activity.isEmpty());
  activity_->setText(activity);

  QObject *document = app_->workspaceModel()->currentDocument();
  QString selection = project->selectedCount() > 0 ? project->selectionText() : QString();
  QString version;
  if (auto *editor = qobject_cast<SoundingEditorModel *>(document))
    selection = tr("%1 of %2 soundings selected").arg(editor->selectedCount()).arg(editor->soundingCount());
  else if (auto *swath = qobject_cast<SwathViewModel *>(document))
    version = swath->fileName();
  else if (auto *grid = qobject_cast<GridViewModel *>(document))
    version = grid->info().value(QStringLiteral("projectionName")).toString();
  else if (auto *terrain = qobject_cast<TerrainViewModel *>(document))
    version = terrain->info().value(QStringLiteral("projection")).toString();
  selection_->setText(selection);
  version_->setText(version);

  const int failed = jobs->failedCount(), warnings = app_->logModel()->warningCount();
  failed_->setVisible(failed > 0);
  failed_->setText(QString::number(failed));
  failed_->setToolTip(tr("Failed jobs: %1").arg(failed));
  warnings_->setVisible(warnings > 0);
  warnings_->setText(QString::number(warnings));
  warnings_->setToolTip(tr("Warnings in the log: %1").arg(warnings));
}

}  // namespace mbstudio::ui
