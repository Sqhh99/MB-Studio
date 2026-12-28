// MB-Studio user interface - pages that show and run things in lists: start,
// line inspector, processing history, programs, formats, plugins.
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextList>
#include <QVBoxLayout>
#include <cmath>

#include "Controls.h"
#include "ListView.h"
#include "Pages.h"
#include "Theme.h"
#include "TrackPlot.h"
#include "mbstudio/api/WidgetView.h"
#include "mbstudio/kernel/Kernel.h"
#include "viewmodels/AppController.h"
#include "viewmodels/FormatListModel.h"
#include "viewmodels/ProcessingViewModel.h"
#include "viewmodels/ProjectViewModel.h"
#include "viewmodels/SwathViewModel.h"
#include "viewmodels/ToolsViewModel.h"
#include "viewmodels/VariantListModel.h"

namespace mbstudio::ui {

namespace {

// a splitter between a list and what is chosen in it
QSplitter *listAndDetail(QWidget *page) {
  auto *layout = new QVBoxLayout(page);
  layout->setContentsMargins(0, 0, 0, 0);
  auto *split = new QSplitter(Qt::Horizontal, page);
  split->setHandleWidth(1);
  split->setChildrenCollapsible(false);
  layout->addWidget(split);
  return split;
}

// Markdown with quiet headings and room between the paragraphs. The first
// heading is left out: the page has a title.
void showMarkdown(QTextBrowser *view, const QString &markdown) {
  view->setMarkdown(markdown);
  QTextDocument *document = view->document();
  QTextCursor cursor(document);
  cursor.beginEditBlock();
  if (document->begin().blockFormat().headingLevel() == 1 && document->blockCount() > 1) {
    cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
  }
  for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
    QTextCursor at(block);
    QTextBlockFormat format = block.blockFormat();
    const int level = format.headingLevel();
    if (level > 0) {
      format.setTopMargin(block == document->begin() ? 4 : level <= 2 ? 22 : 14);
      format.setBottomMargin(6);
      at.setBlockFormat(format);
      at.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
      QTextCharFormat text;
      text.setFont(Theme::font(level <= 2 ? 15 : 13, QFont::DemiBold));
      at.mergeCharFormat(text);
    } else if (block.textList() != nullptr) {
      format.setTopMargin(2);
      format.setBottomMargin(2);
      at.setBlockFormat(format);
    } else if (!format.hasProperty(QTextFormat::BlockCodeFence) && !format.hasProperty(QTextFormat::BlockCodeLanguage) &&
               cursor.currentTable() == nullptr) {
      format.setTopMargin(4);
      format.setBottomMargin(6);
      format.setLineHeight(130, QTextBlockFormat::ProportionalHeight);
      at.setBlockFormat(format);
    }
  }
  cursor.endEditBlock();
}

QPlainTextEdit *console(QWidget *parent) {
  auto *text = new QPlainTextEdit(parent);
  text->setReadOnly(true);
  text->setLineWrapMode(QPlainTextEdit::NoWrap);
  text->setFont(Theme::mono(12));
  text->document()->setDocumentMargin(12);
  return text;
}

}  // namespace

// ---------------------------------------------------------------------------
// Start: create or open something, or go on with something recent.

class StartPage : public QWidget {
  Q_OBJECT
 public:
  StartPage(AppController *app, QWidget *parent) : QWidget(parent), app_(app) {
    setRegion(this, "surface");
    auto *outer = new QHBoxLayout(this);
    outer->addStretch(1);
    auto *column = new QWidget(this);
    column->setMaximumWidth(460);
    outer->addWidget(column, 6);
    outer->addStretch(1);
    auto *layout = new QVBoxLayout(column);
    layout->setSpacing(0);
    layout->addStretch(2);
    auto *title = label(QStringLiteral("MB-Studio"), "heading", column);
    title->setContentsMargins(14, 0, 0, 0);
    layout->addWidget(title);
    auto *about = paragraph(tr("Processing and visualisation of swath sonar and seafloor mapping data"), "muted", column);
    about->setContentsMargins(14, 4, 14, 0);
    layout->addWidget(about);
    layout->addSpacing(18);

    actions_ = new QStandardItemModel(this);
    const bool projects = app->projectModel()->available();
    if (projects) {
      addAction(QStringLiteral("folder-plus"), tr("New project…"), QStringLiteral("ui:newProject"), QStringLiteral("Ctrl+N"));
      addAction(QStringLiteral("folder-open"), tr("Open project…"), QStringLiteral("ui:openProject"),
                QStringLiteral("Ctrl+Shift+O"));
    }
    addAction(QStringLiteral("file"), tr("Open a file…"), QStringLiteral("ui:openFile"), QStringLiteral("Ctrl+O"));
    actionList_ = makeList(actions_, [](const QModelIndex &i) {
      Row row;
      row.icon = i.data(Qt::DecorationRole).toString();
      row.title = i.data(Qt::DisplayRole).toString();
      row.trailing = i.data(Qt::ToolTipRole).toString();
      return row;
    });
    layout->addWidget(actionList_);
    connect(actionList_, &ListView::picked, this,
            [this](const QModelIndex &i) { app_->trigger(i.data(Qt::UserRole).toString()); });
    layout->addSpacing(14);

    recent_ = new QStandardItemModel(this);
    recentList_ = makeList(recent_, [this](const QModelIndex &i) {
      const QString path = i.data(Qt::UserRole).toString();
      const bool project = i.data(Qt::UserRole + 1).toBool();
      Row row;
      row.section = tr("Recent");
      row.icon = project ? QStringLiteral("folder") : AppController::isGridFile(path) ? QStringLiteral("mountain")
                                                                                      : QStringLiteral("waves");
      const QFileInfo info(path);
      row.title = project ? info.completeBaseName() : info.fileName();
      row.trailing = QDir::toNativeSeparators(info.absolutePath());
      row.tip = QDir::toNativeSeparators(path);
      return row;
    });
    recentList_->setObjectName(QStringLiteral("recentList"));
    layout->addWidget(recentList_);
    connect(recentList_, &ListView::picked, this, [this](const QModelIndex &i) {
      const QString path = i.data(Qt::UserRole).toString();
      // the list changes while the file opens
      QTimer::singleShot(0, app_, [app = app_, path]() { app->openFile(path); });
    });
    connect(recentList_, &ListView::menuRequested, this, [this](const QModelIndex &i, const QPoint &pos) {
      const QString path = i.data(Qt::UserRole).toString();
      auto *menu = new Menu(this);
      menu->setAttribute(Qt::WA_DeleteOnClose, true);
      menu->add(tr("Show in folder"), [this, path]() { app_->showInFolder(path); });
      menu->addSeparator();
      menu->add(tr("Clear the recent list"), [this]() {
        app_->clearRecentFiles();
        app_->projectModel()->clearRecentProjects();
      });
      menu->popup(pos);
    });
    layout->addStretch(3);
    auto *version = label(tr("Version %1  ·  MB-System %2").arg(app->version(), app->mbsystemVersion()), "faint", column);
    version->setContentsMargins(14, 0, 0, 14);
    layout->addWidget(version);
    connect(app->projectModel(), &ProjectViewModel::recentProjectsChanged, this, &StartPage::refresh);
    connect(app, &AppController::recentFilesChanged, this, &StartPage::refresh);
    refresh();
  }

 private:
  ListView *makeList(QStandardItemModel *model, ListView::RowFunction function) {
    auto *list = new ListView(this);
    list->setRowFunction(std::move(function));
    list->setModel(model);
    list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setFixedHeight(list->contentHeight());
    return list;
  }

  void addAction(const QString &icon, const QString &text, const QString &command, const QString &shortcut) {
    auto *item = new QStandardItem(text);
    item->setData(icon, Qt::DecorationRole);
    item->setData(command, Qt::UserRole);
    item->setData(shortcut, Qt::ToolTipRole);
    actions_->appendRow(item);
  }

  void refresh() {
    recent_->clear();
    const auto add = [this](const QString &path, bool project) {
      auto *item = new QStandardItem;
      item->setData(path, Qt::UserRole);
      item->setData(project, Qt::UserRole + 1);
      recent_->appendRow(item);
    };
    for (const QString &path : app_->projectModel()->recentProjects().mid(0, 6))
      add(path, true);
    for (const QString &path : app_->recentFiles().mid(0, 6))
      if (!AppController::isProjectFile(path))
        add(path, false);
    recentList_->setFixedHeight(recentList_->contentHeight());
    recentList_->setVisible(recent_->rowCount() > 0);
  }

  AppController *app_;
  QStandardItemModel *actions_, *recent_;
  ListView *actionList_, *recentList_;
};

// ---------------------------------------------------------------------------
// Line inspector: the statistics, navigation and depth profile of one version
// of a survey line (the details are in the inspector on the right).

class Statistic : public QWidget {
 public:
  Statistic(const QString &name, QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addWidget(label(name, "muted", this));
    value_ = label(QString(), "", this);
    value_->setFont(Theme::font(17, QFont::DemiBold));
    layout->addWidget(value_);
  }
  void setValue(const QString &text) { value_->setText(text); }

 private:
  QLabel *value_;
};

class InspectPage : public QWidget {
  Q_OBJECT
 public:
  InspectPage(AppController *app, SwathViewModel *swath, QWidget *parent) : QWidget(parent), app_(app), swath_(swath) {
    setRegion(this, "surface");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    empty_ = new EmptyState(this);
    layout->addWidget(empty_, 1);
    content_ = new QWidget(this);
    layout->addWidget(content_, 1);
    auto *column = new QVBoxLayout(content_);
    column->setContentsMargins(24, 18, 24, 18);
    column->setSpacing(10);
    auto *strip = new QHBoxLayout;
    strip->setSpacing(32);
    records_ = new Statistic(tr("Survey records"), content_);
    good_ = new Statistic(tr("Good beams"), content_);
    duration_ = new Statistic(tr("Duration"), content_);
    length_ = new Statistic(tr("Track length"), content_);
    for (Statistic *s : {records_, good_, duration_, length_})
      strip->addWidget(s);
    strip->addStretch(1);
    column->addLayout(strip);
    column->addSpacing(6);
    column->addWidget(separator(Qt::Horizontal, content_));
    column->addSpacing(4);
    column->addWidget(label(tr("Navigation"), "strong", content_));
    track_ = new TrackPlot(content_);
    track_->setMinimumHeight(140);
    column->addWidget(track_, 3);
    column->addWidget(label(tr("Centre beam depth"), "strong", content_));
    profile_ = new TrackPlot(content_);
    profile_->setGeographic(false);
    profile_->setInvertY(true);
    profile_->setXLabel(tr("seconds since start of file"));
    profile_->setMinimumHeight(120);
    column->addWidget(profile_, 2);
    connect(empty_, &EmptyState::triggered, this, [this]() {
      if (swath_->busy())
        swath_->cancel();
      else
        app_->trigger(QStringLiteral("ui:openFile"));
    });
    connect(swath_, &SwathViewModel::stateChanged, this, &InspectPage::refresh);
    refresh();
  }

 private:
  static QString duration(const QVariant &hours) {
    if (!hours.isValid())
      return QStringLiteral("–");
    const double h = hours.toDouble(), seconds = h * 3600.0;
    if (seconds < 120.0)
      return formatNumber(seconds, 1) + QStringLiteral(" s");
    if (h < 2.0)
      return formatNumber(seconds / 60.0, 1) + QStringLiteral(" min");
    return formatNumber(h, 2) + QStringLiteral(" h");
  }

  void refresh() {
    const bool ready = swath_->loaded() && !swath_->busy();
    content_->setVisible(ready);
    empty_->setVisible(!ready);
    if (swath_->busy()) {
      empty_->setBusy(tr("Reading %1…").arg(swath_->fileName()));
    } else if (!swath_->error().isEmpty()) {
      empty_->setContent(QStringLiteral("triangle-alert"), tr("The file could not be read"), swath_->error(),
                         tr("Open swath file…"));
    } else if (!ready) {
      empty_->setContent(QStringLiteral("waves"), tr("Inspect a swath sonar file"),
                         tr("Open a file in any of the formats supported by MB-System (for example .all, .kmall, .s7k, "
                            ".gsf, .mb88) to see its statistics, navigation and depth profile."),
                         tr("Open swath file…"));
    }
    if (!ready)
      return;
    const QVariantMap s = swath_->summary();
    records_->setValue(QLocale().toString(s.value(QStringLiteral("records")).toLongLong()));
    good_->setValue(formatNumber(s.value(QStringLiteral("goodPercent")), 1) + QStringLiteral(" %"));
    duration_->setValue(duration(s.value(QStringLiteral("durationHours"))));
    length_->setValue(formatNumber(s.value(QStringLiteral("trackLengthKm")), 3) + QStringLiteral(" km"));
    track_->setPoints(swath_->track());
    profile_->setPoints(swath_->profile());
  }

  AppController *app_;
  SwathViewModel *swath_;
  EmptyState *empty_;
  QWidget *content_;
  Statistic *records_, *good_, *duration_, *length_;
  TrackPlot *track_, *profile_;
};

// ---------------------------------------------------------------------------
// Processing history: what ran, with which commands, what it made, its log. A
// job runs again as a new attempt, or its settings are loaded to change them.

class HistoryPage : public QWidget {
  Q_OBJECT
 public:
  HistoryPage(AppController *app, QWidget *parent)
      : QWidget(parent),
        app_(app),
        project_(app->projectModel()),
        history_(qobject_cast<VariantListModel *>(project_->history())) {
    setRegion(this, "surface");
    split_ = listAndDetail(this);
    auto *left = new QWidget(split_);
    left->setMinimumWidth(220);
    list_ = new ListView(left);
    list_->setObjectName(QStringLiteral("historyList"));
    auto *leftColumn = new QVBoxLayout(left);
    leftColumn->setContentsMargins(0, 8, 0, 0);
    leftColumn->addWidget(list_);
    list_->setKeyboardPicks(true);
    list_->setRowFunction([this](const QModelIndex &i) {
      const QVariantMap r = history_->get(i.row());
      Row row;
      const QString state = r.value(QStringLiteral("state")).toString();
      row.icon = Theme::jobStateIcon(state);
      row.iconColor = Theme::jobState(state);
      row.spinning = state == QLatin1String("running");
      row.title = r.value(QStringLiteral("title")).toString();
      row.subtitle = QStringList({r.value(QStringLiteral("started")).toString(), r.value(QStringLiteral("duration")).toString()})
                         .filter(QRegularExpression(QStringLiteral(".")))
                         .join(QStringLiteral("  ·  "));
      if (row.subtitle.isEmpty())
        row.subtitle = QStringLiteral("–");
      row.trailing = QStringLiteral("#%1").arg(r.value(QStringLiteral("sequence")).toLongLong());
      row.selected = r.value(QStringLiteral("sequence")).toLongLong() == shown_;
      return row;
    });
    list_->setModel(history_);
    detail_ = new ScrollPanel(split_);
    detail_->body()->setContentsMargins(28, 20, 28, 24);
    split_->setSizes({340, 700});
    split_->setStretchFactor(1, 1);
    empty_ = new EmptyState(this);
    empty_->setContent(QStringLiteral("history"), tr("No processing yet"),
                       tr("Every import, cleaning, processing, gridding and export job of the project is recorded here "
                          "with its exact commands, products and log."));
    layout()->addWidget(empty_);
    connect(list_, &ListView::picked, this, [this](const QModelIndex &i) {
      show(history_->get(i.row()).value(QStringLiteral("sequence")).toLongLong());
    });
    connect(history_, &QAbstractItemModel::modelReset, this, &HistoryPage::refresh);
    connect(history_, &QAbstractItemModel::dataChanged, this, &HistoryPage::refresh);
    connect(history_, &VariantListModel::countChanged, this, &HistoryPage::refresh);
    refresh();
  }

 private:
  static QString stateText(const QString &state) {
    return state == QLatin1String("completed")   ? tr("Completed")
           : state == QLatin1String("failed")    ? tr("Failed")
           : state == QLatin1String("cancelled") ? tr("Cancelled")
           : state == QLatin1String("running")   ? tr("Running")
           : state == QLatin1String("queued")    ? tr("Waiting")
                                                 : state;
  }

  QVariantMap record(qint64 sequence) const {
    for (const QVariantMap &r : history_->items())
      if (r.value(QStringLiteral("sequence")).toLongLong() == sequence)
        return r;
    return QVariantMap();
  }

  void refresh() {
    const bool any = history_->count() > 0;
    split_->setVisible(any);
    empty_->setVisible(!any);
    if (!any) {
      shown_ = 0;
      return;
    }
    // stay on the job that is shown; the newest one first
    const qint64 newest = history_->get(0).value(QStringLiteral("sequence")).toLongLong();
    const bool follow = shown_ == 0 || shown_ == newest_ || record(shown_).isEmpty();
    newest_ = newest;
    show(follow ? newest : shown_);
  }

  void show(qint64 sequence) {
    const QVariantMap r = record(sequence);
    shown_ = sequence;
    list_->viewport()->update();
    if (r == record_)
      return;
    record_ = r;
    QVBoxLayout *body = detail_->body();
    clearLayout(body);
    QWidget *in = detail_->widget();
    const QString state = r.value(QStringLiteral("state")).toString();
    const QString logPath = r.value(QStringLiteral("logPath")).toString();
    auto *title = new TitleRow(in);
    title->setTitle(r.value(QStringLiteral("title")).toString());
    if (!logPath.isEmpty()) {
      title->addButton(QStringLiteral("file-text"), tr("Open log file"), [this, logPath]() { app_->openPath(logPath); });
      title->addButton(QStringLiteral("folder-open"), tr("Show the job folder"),
                       [this, logPath]() { app_->showInFolder(logPath); });
    }
    body->addWidget(title);
    auto *facts = new PropertyList(in);
    facts->set(tr("State"), stateText(state));
    facts->set(tr("Started"), r.value(QStringLiteral("started")).toString());
    facts->set(tr("Duration"), r.value(QStringLiteral("duration")).toString());
    if (r.value(QStringLiteral("attempt")).toInt() > 1)
      facts->set(tr("Attempt"), tr("%1 (of job #%2)")
                                    .arg(r.value(QStringLiteral("attempt")).toInt())
                                    .arg(r.value(QStringLiteral("retryOf")).toLongLong()));
    body->addWidget(facts);
    if (!r.value(QStringLiteral("error")).toString().isEmpty())
      body->addWidget(paragraph(r.value(QStringLiteral("error")).toString(), "danger", in));
    if (r.value(QStringLiteral("canRetry")).toBool()) {
      auto *row = new QHBoxLayout;
      auto *again = new Button(tr("Run again"), Button::Outline, in);
      again->setObjectName(QStringLiteral("retryJob"));
      connect(again, &QAbstractButton::clicked, this, [this, sequence]() { project_->retryJob(sequence); });
      row->addWidget(again);
      if (r.value(QStringLiteral("kind")).toString() != QLatin1String("import")) {
        auto *change = new Button(tr("Change settings…"), Button::Outline, in);
        connect(change, &QAbstractButton::clicked, this, [this, sequence]() {
          if (app_->processingModel()->loadRequest(sequence))
            app_->trigger(QStringLiteral("ui:panel:") + app_->processingModel()->kind());
        });
        row->addWidget(change);
      }
      row->addStretch(1);
      body->addLayout(row);
    }
    const QString commands = r.value(QStringLiteral("commands")).toString();
    if (!commands.isEmpty()) {
      body->addSpacing(6);
      body->addWidget(label(tr("Commands"), "muted", in));
      auto *code = new CodeBlock(in);
      code->setText(commands);
      body->addWidget(code);
    }
    const QStringList outputs = r.value(QStringLiteral("outputs")).toStringList();
    if (!outputs.isEmpty()) {
      body->addSpacing(6);
      body->addWidget(label(tr("Products"), "muted", in));
      for (const QString &path : outputs.mid(0, 40)) {
        auto *line = new ElidedLabel(path, in);
        line->setMode(Qt::ElideMiddle);
        line->setTextFont(Theme::mono(11));
        body->addWidget(line);
      }
      if (outputs.size() > 40)
        body->addWidget(label(tr("… and %1 more").arg(outputs.size() - 40), "faint", in));
    }
    body->addStretch(1);
  }

  AppController *app_;
  ProjectViewModel *project_;
  VariantListModel *history_;
  QSplitter *split_;
  ListView *list_;
  ScrollPanel *detail_;
  EmptyState *empty_;
  qint64 shown_ = 0, newest_ = 0;
  QVariantMap record_;
};

// ---------------------------------------------------------------------------
// Programs: the MB-System command line programs with their help.

class ProgramsPage : public QWidget {
  Q_OBJECT
 public:
  ProgramsPage(AppController *app, QWidget *parent) : QWidget(parent), app_(app), tools_(app->toolsModel()) {
    setRegion(this, "surface");
    QSplitter *split = listAndDetail(this);

    auto *left = new QWidget(split);
    left->setMinimumWidth(200);
    auto *leftColumn = new QVBoxLayout(left);
    leftColumn->setContentsMargins(0, 10, 0, 0);
    leftColumn->setSpacing(6);
    auto *search = new SearchEdit(tr("Search programs"), left);
    search->edit()->setText(tools_->filter());
    auto *searchRow = new QHBoxLayout;
    searchRow->setContentsMargins(10, 0, 10, 0);
    searchRow->addWidget(search);
    leftColumn->addLayout(searchRow);
    list_ = new ListView(left);
    list_->setObjectName(QStringLiteral("programList"));
    list_->setKeyboardPicks(true);
    list_->setPlaceholder(tr("No program matches."));
    list_->setRowFunction([this](const QModelIndex &i) {
      Row row;
      row.section = i.data(ToolsViewModel::CategoryRole).toString();
      row.title = i.data(ToolsViewModel::NameRole).toString();
      row.mono = true;
      row.dim = !i.data(ToolsViewModel::AvailableRole).toBool();
      row.tip = i.data(ToolsViewModel::SummaryRole).toString();
      row.selected = row.title == tools_->current().value(QStringLiteral("name")).toString();
      return row;
    });
    list_->setModel(tools_);
    leftColumn->addWidget(list_, 1);
    connect(search->edit(), &QLineEdit::textChanged, tools_, &ToolsViewModel::setFilter);
    connect(list_, &ListView::picked, this, [this](const QModelIndex &i) { tools_->setCurrentIndex(i.row()); });

    auto *right = new QWidget(split);
    auto *column = new QVBoxLayout(right);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    empty_ = new EmptyState(right);
    empty_->setContent(QStringLiteral("square-terminal"), tr("MB-System programs"),
                       tr("Choose a program on the left. MB-Studio runs the same command line programs that are installed "
                          "in its bin directory, so every step can also be scripted from a console."));
    column->addWidget(empty_, 1);
    form_ = new QWidget(right);
    column->addWidget(form_, 1);
    auto *form = new QVBoxLayout(form_);
    form->setContentsMargins(24, 16, 24, 0);
    form->setSpacing(8);
    auto *head = new QHBoxLayout;
    name_ = label(QString(), "title", form_);
    name_->setFont(Theme::mono(15));
    head->addWidget(name_);
    missing_ = label(tr("not installed"), "danger", form_);
    head->addSpacing(6);
    head->addWidget(missing_);
    head->addStretch(1);
    form->addLayout(head);
    summary_ = paragraph(QString(), "muted", form_);
    form->addWidget(summary_);
    form->addSpacing(4);
    arguments_ = new QLineEdit(form_);
    arguments_->setObjectName(QStringLiteral("toolArguments"));
    arguments_->setFont(Theme::mono(12));
    auto *example = new Button(tr("Example"), Button::Ghost, form_);
    example->setToolTip(tr("Fill in example arguments"));
    example_ = example;
    run_ = new Button(tr("Run"), Button::Primary, form_);
    run_->setObjectName(QStringLiteral("runTool"));
    directory_ = new PathEdit(PathEdit::Folder, tr("Working directory"), form_);
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(1, 1);
    grid->addWidget(label(tr("Arguments"), "muted", form_), 0, 0);
    grid->addWidget(arguments_, 0, 1);
    grid->addWidget(example, 0, 2);
    grid->addWidget(run_, 0, 3);
    grid->addWidget(label(tr("Working directory"), "muted", form_), 1, 0);
    grid->addWidget(directory_, 1, 1, 1, 3);
    form->addLayout(grid);
    form->addSpacing(4);
    auto *tabs = new QHBoxLayout;
    tabs->setSpacing(1);
    tabs_ = new Segmented(form_);
    tabs_->setObjectName(QStringLiteral("toolTabs"));
    tabs_->addText(tr("Help"));
    tabs_->addText(tr("Output"));
    tabs->addWidget(tabs_);
    tabs->addSpacing(8);
    state_ = label(QString(), "faint", form_);
    tabs->addWidget(state_, 1);
    web_ = new IconButton(QStringLiteral("external-link"), tr("Open the help page in the web browser"), form_);
    usage_ = new IconButton(QStringLiteral("terminal"), tr("Run the program with -h and show its usage message"), form_);
    copy_ = new IconButton(QStringLiteral("copy"), tr("Copy output"), form_);
    clear_ = new IconButton(QStringLiteral("trash-2"), tr("Clear"), form_);
    for (IconButton *b : {usage_, web_, copy_, clear_})
      tabs->addWidget(b);
    form->addLayout(tabs);
    form->addWidget(separator(Qt::Horizontal, form_));
    stack_ = new QStackedWidget(form_);
    help_ = new QTextBrowser(stack_);
    help_->setObjectName(QStringLiteral("helpView"));
    help_->setOpenExternalLinks(true);
    help_->document()->setDocumentMargin(4);
    output_ = console(stack_);
    output_->setObjectName(QStringLiteral("toolOutput"));
    output_->document()->setDocumentMargin(4);
    stack_->addWidget(help_);
    stack_->addWidget(output_);
    form->addWidget(stack_, 1);
    split->setSizes({250, 800});
    split->setStretchFactor(1, 1);

    connect(arguments_, &QLineEdit::textEdited, tools_, &ToolsViewModel::setArguments);
    connect(arguments_, &QLineEdit::returnPressed, this, [this]() {
      if (!tools_->running())
        tools_->run();
    });
    connect(directory_, &PathEdit::pathEdited, tools_, &ToolsViewModel::setWorkingDirectory);
    connect(example, &QAbstractButton::clicked, tools_, &ToolsViewModel::useExample);
    connect(run_, &QAbstractButton::clicked, this, [this]() { tools_->running() ? tools_->stop() : tools_->run(); });
    connect(usage_, &QAbstractButton::clicked, tools_, &ToolsViewModel::showHelp);
    connect(web_, &QAbstractButton::clicked, this, [this]() { tools_->openHelpPage(); });
    connect(copy_, &QAbstractButton::clicked, this, [this]() { app_->copyToClipboard(tools_->output()); });
    connect(clear_, &QAbstractButton::clicked, tools_, &ToolsViewModel::clearOutput);
    connect(tabs_, &Segmented::activated, this, &ProgramsPage::showTab);
    connect(tools_, &ToolsViewModel::currentChanged, this, [this]() {
      list_->viewport()->update();
      if (!tools_->running() && tools_->output().isEmpty())
        showTab(0);
      refresh();
    });
    connect(tools_, &ToolsViewModel::argumentsChanged, this, &ProgramsPage::refresh);
    connect(tools_, &ToolsViewModel::runningChanged, this, [this]() {
      if (tools_->running())
        showTab(1);
      refresh();
    });
    connect(tools_, &ToolsViewModel::outputChanged, this, &ProgramsPage::showOutput);
    connect(tools_, &ToolsViewModel::helpChanged, this, &ProgramsPage::showHelp);
    connect(&Theme::instance(), &Theme::changed, this, &ProgramsPage::showHelp);
    showHelp();
    showOutput();
    showTab(tools_->running() || !tools_->output().isEmpty() ? 1 : 0);
  }

 private:
  void showTab(int index) {
    tabs_->setCurrentIndex(index);
    stack_->setCurrentIndex(index);
    refresh();
  }

  void showHelp() {
    const Colors &c = Theme::colors();
    help_->document()->setDefaultStyleSheet(QStringLiteral("a { color: %1; }").arg(c.accent.name()));
    if (tools_->helpText().isEmpty())
      help_->setPlainText(tr("No help page is available for this program. Its own usage message is shown by the button above."));
    else
      showMarkdown(help_, tools_->helpText());
    help_->verticalScrollBar()->setValue(0);
    refresh();
  }

  void showOutput() {
    const QString text = tools_->output();
    const QString shown = output_->toPlainText();
    QScrollBar *bar = output_->verticalScrollBar();
    const bool atEnd = bar->value() >= bar->maximum() - 4;
    if (!shown.isEmpty() && text.startsWith(shown)) {
      // append, so that a selection and the scroll position stay
      QTextCursor cursor(output_->document());
      cursor.movePosition(QTextCursor::End);
      cursor.insertText(text.mid(shown.size()));
    } else if (text != shown) {
      output_->setPlainText(text);
    }
    if (atEnd)
      bar->setValue(bar->maximum());
    refresh();
  }

  void refresh() {
    const QVariantMap tool = tools_->current();
    const bool any = tool.contains(QStringLiteral("name"));
    empty_->setVisible(!any);
    form_->setVisible(any);
    if (!any)
      return;
    const bool available = tool.value(QStringLiteral("available")).toBool();
    const QString example = tool.value(QStringLiteral("example")).toString();
    name_->setText(tool.value(QStringLiteral("name")).toString());
    summary_->setText(tool.value(QStringLiteral("summary")).toString());
    missing_->setVisible(!available);
    if (arguments_->text() != tools_->arguments())
      arguments_->setText(tools_->arguments());
    arguments_->setPlaceholderText(example.isEmpty() ? QString() : tr("e.g. %1").arg(example));
    arguments_->setToolTip(tools_->commandPreview());
    example_->setVisible(!example.isEmpty());
    directory_->setPath(tools_->workingDirectory());
    run_->setText(tools_->running() ? tr("Stop") : tr("Run"));
    run_->setEnabled(available || tools_->running());
    const bool output = tabs_->currentIndex() == 1;
    usage_->setVisible(!output);
    usage_->setEnabled(available && !tools_->running());
    web_->setVisible(!output && !tools_->helpText().isEmpty());
    copy_->setVisible(output);
    clear_->setVisible(output);
    QString state;
    if (output)
      state = tools_->running()                 ? tr("Running…")
              : !tools_->lastError().isEmpty()  ? tools_->lastError()
              : !tools_->output().isEmpty()     ? tr("exit %1").arg(tools_->exitCode())
                                                : QString();
    else if (!tools_->helpText().isEmpty() && tools_->helpLanguage() != app_->effectiveLanguage())
      state = tr("This page is not available in your language yet; the English page is shown.");
    state_->setText(state);
  }

  AppController *app_;
  ToolsViewModel *tools_;
  ListView *list_;
  EmptyState *empty_;
  QWidget *form_;
  QLabel *name_, *missing_, *summary_, *state_;
  QLineEdit *arguments_;
  PathEdit *directory_;
  Button *run_, *example_;
  Segmented *tabs_;
  IconButton *web_, *usage_, *copy_, *clear_;
  QStackedWidget *stack_;
  QTextBrowser *help_;
  QPlainTextEdit *output_;
};

// ---------------------------------------------------------------------------
// Formats supported by MB-System.

class FormatsPage : public QWidget {
  Q_OBJECT
 public:
  FormatsPage(AppController *app, QWidget *parent) : QWidget(parent), app_(app), formats_(app->formatModel()) {
    setRegion(this, "surface");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 14, 0, 0);
    layout->setSpacing(8);
    auto *head = new QHBoxLayout;
    head->setContentsMargins(16, 0, 16, 0);
    head->setSpacing(12);
    auto *search = new SearchEdit(tr("Search by id, name, sonar or vendor"), this);
    search->setMaximumWidth(420);
    search->edit()->setText(formats_->filter());
    head->addWidget(search, 1);
    count_ = label(QString(), "faint", this);
    head->addWidget(count_);
    head->addStretch(1);
    layout->addLayout(head);
    auto *list = new ListView(this);
    list->setObjectName(QStringLiteral("formatList"));
    list->setPlaceholder(tr("No format matches."));
    list->setRowFunction([this](const QModelIndex &i) {
      Row row;
      row.lead = i.data(FormatListModel::IdRole).toString();
      row.leadWidth = 34;
      row.title = i.data(FormatListModel::NameRole).toString() + QStringLiteral("  ") +
                  i.data(FormatListModel::DescriptionRole).toString();
      row.subtitle = i.data(FormatListModel::AttributesRole).toString().simplified();
      row.tip = i.data(FormatListModel::AttributesRole).toString();
      row.actions = {{0, QStringLiteral("square-terminal"), tr("Describe with mbformat"), false, QColor()}};
      return row;
    });
    list->setModel(formats_);
    layout->addWidget(list, 1);
    connect(search->edit(), &QLineEdit::textChanged, formats_, &FormatListModel::setFilter);
    connect(formats_, &FormatListModel::countChanged, this, &FormatsPage::refresh);
    const auto describe = [this](const QModelIndex &i) {
      const QString id = i.data(FormatListModel::IdRole).toString();
      if (!app_->toolsModel()->selectTool(QStringLiteral("mbformat")))
        return;
      app_->toolsModel()->setArguments(QStringLiteral("-F") + id);
      app_->openWorkspace(QStringLiteral("programs"));
      app_->toolsModel()->run();
    };
    connect(list, &ListView::actionTriggered, this, describe);
    connect(list, &ListView::opened, this, describe);
    refresh();
  }

 private:
  void refresh() {
    count_->setText(tr("%1 of %2 formats").arg(formats_->count()).arg(formats_->totalCount()));
    count_->setToolTip(tr("The format id is the MBIO -F option of every program."));
  }

  AppController *app_;
  FormatListModel *formats_;
  QLabel *count_;
};

// ---------------------------------------------------------------------------
// Plugins of the kernel, the services they provide and their commands.

class PluginsPage : public QWidget {
  Q_OBJECT
 public:
  PluginsPage(AppController *app, QWidget *parent) : QWidget(parent) {
    setRegion(this, "surface");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *panel = new ScrollPanel(this);
    layout->addWidget(panel);
    QVBoxLayout *body = panel->body();
    body->setContentsMargins(28, 20, 28, 24);
    QWidget *in = panel->widget();
    in->setMaximumWidth(860);
    body->addWidget(paragraph(
        tr("MB-System support and this user interface are plugins of a small kernel. The same services can be used without "
           "the interface, for example with \"mbstudio --command swath.inspect path=…\"."),
        "muted", in));
    const QVariantList services = app->services(), commands = app->commands();
    for (const QVariant &v : app->plugins()) {
      const QVariantMap p = v.toMap();
      const QString id = p.value(QStringLiteral("id")).toString();
      const QString state = p.value(QStringLiteral("state")).toString();
      body->addSpacing(4);
      body->addWidget(separator(Qt::Horizontal, in));
      auto *head = new QHBoxLayout;
      head->addWidget(label(p.value(QStringLiteral("name")).toString(), "strong", in));
      head->addSpacing(6);
      head->addWidget(label(state, state == QLatin1String("active") ? "faint" : "danger", in));
      head->addStretch(1);
      head->addWidget(label(p.value(QStringLiteral("version")).toString(), "faint", in));
      body->addLayout(head);
      body->addWidget(paragraph(p.value(QStringLiteral("description")).toString(), "muted", in));
      if (!p.value(QStringLiteral("error")).toString().isEmpty())
        body->addWidget(paragraph(p.value(QStringLiteral("error")).toString(), "danger", in));
      auto *facts = new PropertyList(in);
      facts->set(tr("Id"), id, true);
      facts->set(tr("Services"), owned(services, id, QStringLiteral("provider")), true);
      facts->set(tr("Commands"), owned(commands, id, QStringLiteral("owner")), true);
      facts->set(tr("File"), p.value(QStringLiteral("path")).toString(), true);
      body->addWidget(facts);
    }
    body->addStretch(1);
  }

 private:
  static QString owned(const QVariantList &items, const QString &plugin, const QString &key) {
    QStringList out;
    for (const QVariant &v : items)
      if (v.toMap().value(key).toString() == plugin)
        out << v.toMap().value(QStringLiteral("id")).toString();
    return out.join(QStringLiteral(", "));
  }
};

// ---------------------------------------------------------------------------

QWidget *createStartPage(AppController *app, QWidget *parent) { return new StartPage(app, parent); }

QWidget *createInspectPage(AppController *app, QObject *document, QWidget *parent) {
  auto *swath = qobject_cast<SwathViewModel *>(document);
  return swath != nullptr ? new InspectPage(app, swath, parent) : nullptr;
}

QWidget *createHistoryPage(AppController *app, QWidget *parent) { return new HistoryPage(app, parent); }
QWidget *createProgramsPage(AppController *app, QWidget *parent) { return new ProgramsPage(app, parent); }
QWidget *createFormatsPage(AppController *app, QWidget *parent) { return new FormatsPage(app, parent); }
QWidget *createPluginsPage(AppController *app, QWidget *parent) { return new PluginsPage(app, parent); }

QWidget *createPage(AppController *app, const QString &view, QObject *document, const QString &argument, QWidget *parent) {
  QWidget *page = nullptr;
  if (view == QLatin1String("start"))
    page = createStartPage(app, parent);
  else if (view == QLatin1String("map"))
    page = createMapPage(app, parent);
  else if (view == QLatin1String("grid"))
    page = createGridPage(app, document, parent);
  else if (view == QLatin1String("terrain"))
    page = createTerrainPage(app, document, parent);
  else if (view == QLatin1String("inspect"))
    page = createInspectPage(app, document, parent);
  else if (view == QLatin1String("editor"))
    page = createEditorPage(app, document, parent);
  else if (view == QLatin1String("figure"))
    page = createFigurePage(app, argument, parent);
  else if (view == QLatin1String("history"))
    page = createHistoryPage(app, parent);
  else if (view == QLatin1String("programs"))
    page = createProgramsPage(app, parent);
  else if (view == QLatin1String("formats"))
    page = createFormatsPage(app, parent);
  else if (view == QLatin1String("plugins"))
    page = createPluginsPage(app, parent);
  else if (app->kernel() != nullptr)
    // a view of another plugin (see WidgetView.h)
    if (const auto raw = app->kernel()->services().getRaw(viewServiceId(view.toStdString())))
      page = static_cast<IWidgetView *>(raw.get())->createWidget(argument.toStdString(), parent);
  if (page == nullptr) {
    auto *empty = new EmptyState(parent);
    empty->setContent(QStringLiteral("puzzle"), AppController::tr("This view is not available"),
                      AppController::tr("The plugin that shows it is not loaded, or could not open the document."));
    page = empty;
  }
  return page;
}

}  // namespace mbstudio::ui

#include "InfoPages.moc"
