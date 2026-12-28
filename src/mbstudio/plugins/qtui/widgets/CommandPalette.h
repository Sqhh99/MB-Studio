// MB-Studio user interface - the command palette (Ctrl+Shift+P): every action
// with its shortcut, and with a search text also the survey lines, products,
// MB-System programs and kernel commands.
#pragma once

#include <QVector>
#include <QWidget>
#include <functional>

class QStandardItemModel;

namespace mbstudio::ui {

class AppController;
class ListView;
class SearchEdit;

class CommandPalette : public QWidget {
  Q_OBJECT
 public:
  explicit CommandPalette(AppController *app, QWidget *window);
  void open();
  // Actions for which it returns false are left out.
  void setUsable(std::function<bool(const QString &command)> usable) { usable_ = std::move(usable); }

 signals:
  // a product was chosen
  void productChosen(const QString &assetId);

 protected:
  void paintEvent(QPaintEvent *event) override;
  bool eventFilter(QObject *object, QEvent *event) override;

 private:
  std::function<bool(const QString &)> usable_;
  struct Entry {
    QString section, icon, title, detail, search;
    bool always = false;  // also shown without a search text
    std::function<void()> run;
  };
  void place();
  void rebuild();
  void filter();
  void move(int step);
  void run(int row);
  AppController *app_;
  SearchEdit *search_;
  QStandardItemModel *model_;
  ListView *list_;
  QVector<Entry> entries_;
  QVector<int> shown_;
  int current_ = 0;
};

}  // namespace mbstudio::ui
