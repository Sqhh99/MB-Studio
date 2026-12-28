#include "Theme.h"

#include <QApplication>
#include <QFile>
#include <QFontDatabase>
#include <QHash>
#include <QPainter>
#include <QPalette>
#include <QStyleFactory>
#include <QSvgRenderer>

namespace mbstudio::ui {

namespace {

Colors darkColors() {
  Colors c;
  c.dark = true;
  c.canvas = QColor(0x0B, 0x0B, 0x0D);
  c.base = QColor(0x0F, 0x0F, 0x11);
  c.chrome = QColor(0x14, 0x14, 0x17);
  c.popover = QColor(0x1B, 0x1B, 0x1F);
  c.border = QColor(0x25, 0x25, 0x2A);
  c.borderStrong = QColor(0x33, 0x33, 0x3A);
  c.hover = QColor(0x1E, 0x1E, 0x23);
  c.active = QColor(0x29, 0x29, 0x30);
  c.text = QColor(0xEC, 0xEC, 0xEF);
  c.muted = QColor(0xA6, 0xA6, 0xB0);
  c.faint = QColor(0x80, 0x80, 0x8B);
  c.accent = QColor(0x7C, 0x88, 0xF2);
  c.accentSoft = QColor(0x25, 0x28, 0x40);
  c.primary = QColor(0xEC, 0xEC, 0xEF);
  c.primaryText = QColor(0x14, 0x14, 0x17);
  c.success = QColor(0x4C, 0xB7, 0x82);
  c.warning = QColor(0xE2, 0xB3, 0x40);
  c.danger = QColor(0xF0, 0x6A, 0x6A);
  return c;
}

Colors lightColors() {
  Colors c;
  c.dark = false;
  c.canvas = QColor(0xF4, 0xF4, 0xF6);
  c.base = QColor(0xFF, 0xFF, 0xFF);
  c.chrome = QColor(0xFA, 0xFA, 0xFB);
  c.popover = QColor(0xFF, 0xFF, 0xFF);
  c.border = QColor(0xE7, 0xE7, 0xEB);
  c.borderStrong = QColor(0xD5, 0xD5, 0xDC);
  c.hover = QColor(0xF0, 0xF0, 0xF3);
  c.active = QColor(0xE6, 0xE6, 0xEB);
  c.text = QColor(0x18, 0x18, 0x1B);
  c.muted = QColor(0x55, 0x55, 0x60);
  c.faint = QColor(0x73, 0x73, 0x7E);
  c.accent = QColor(0x4F, 0x5B, 0xD0);
  c.accentSoft = QColor(0xE9, 0xEB, 0xFB);
  c.primary = QColor(0x1C, 0x1C, 0x20);
  c.primaryText = QColor(0xFA, 0xFA, 0xFA);
  c.success = QColor(0x1D, 0x86, 0x4F);
  c.warning = QColor(0xA1, 0x62, 0x07);
  c.danger = QColor(0xD1, 0x2F, 0x2F);
  return c;
}

// The first installed font of a list, so that the interface looks the same
// where Inter is installed and uses the system's own face elsewhere.
QString firstInstalled(const QStringList &wanted, const QString &fallback) {
  const QStringList installed = QFontDatabase::families();
  for (const QString &family : wanted)
    if (installed.contains(family, Qt::CaseInsensitive))
      return family;
  return fallback;
}

QString uiFamily() {
  static const QString family =
      firstInstalled({QStringLiteral("Inter"), QStringLiteral("Inter Variable"), QStringLiteral("Segoe UI Variable Text"),
                      QStringLiteral("Segoe UI"), QStringLiteral("SF Pro Text"), QStringLiteral("Noto Sans")},
                     QFontDatabase::systemFont(QFontDatabase::GeneralFont).family());
  return family;
}

QString monoFamily() {
  static const QString family =
      firstInstalled({QStringLiteral("JetBrains Mono"), QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"),
                      QStringLiteral("SF Mono"), QStringLiteral("Menlo"), QStringLiteral("DejaVu Sans Mono")},
                     QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
  return family;
}

}  // namespace

Theme::Theme() : colors_(darkColors()) {}

Theme &Theme::instance() {
  static Theme theme;
  return theme;
}

void Theme::install(QApplication &app) {
  // one style on every platform; the style sheet and the widgets of
  // Controls.h do the rest
  app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
  app.setFont(font());
  instance().apply();
}

void Theme::setDark(bool dark) {
  if (colors_.dark == dark)
    return;
  colors_ = dark ? darkColors() : lightColors();
  apply();
  emit changed();
}

void Theme::apply() {
  if (qApp == nullptr)
    return;
  const Colors &c = colors_;
  QPalette p;
  p.setColor(QPalette::Window, c.chrome);
  p.setColor(QPalette::Base, c.base);
  p.setColor(QPalette::AlternateBase, c.chrome);
  p.setColor(QPalette::Button, c.chrome);
  p.setColor(QPalette::ToolTipBase, c.popover);
  p.setColor(QPalette::ToolTipText, c.text);
  for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::BrightText})
    p.setColor(role, c.text);
  p.setColor(QPalette::PlaceholderText, c.faint);
  p.setColor(QPalette::Highlight, c.accent);
  p.setColor(QPalette::HighlightedText, c.dark ? QColor(0x10, 0x10, 0x14) : QColor(Qt::white));
  p.setColor(QPalette::Link, c.accent);
  p.setColor(QPalette::LinkVisited, c.accent);
  p.setColor(QPalette::Mid, c.border);
  p.setColor(QPalette::Dark, c.border);
  p.setColor(QPalette::Light, c.border);
  p.setColor(QPalette::Shadow, c.border);
  for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
    p.setColor(QPalette::Disabled, role, c.faint);
  qApp->setPalette(p);
  qApp->setStyleSheet(styleSheet());
}

QFont Theme::font(int pixels, int weight) {
  QFont f(uiFamily());
  f.setPixelSize(pixels);
  f.setWeight(static_cast<QFont::Weight>(weight));
  return f;
}

QFont Theme::mono(int pixels) {
  QFont f(monoFamily());
  f.setPixelSize(pixels);
  f.setStyleHint(QFont::Monospace);
  return f;
}

QString Theme::styleSheet() const {
  QString css = QStringLiteral(R"css(
QToolTip { background: @popover; color: @text; border: 1px solid @borderStrong; padding: 4px 7px; font-size: 12px; }

QWidget[region="surface"] { background: @base; }
QWidget[region="chrome"] { background: @chrome; }
QWidget[region="canvas"] { background: @canvas; }

QLabel { background: transparent; }
QLabel[role="heading"] { font-size: 18px; font-weight: 600; }
QLabel[role="title"] { font-size: 14px; font-weight: 600; }
QLabel[role="strong"] { font-weight: 500; }
QLabel[role="muted"] { color: @muted; font-size: 12px; }
QLabel[role="faint"] { color: @faint; font-size: 12px; }
QLabel[role="danger"] { color: @danger; font-size: 12px; }
QLabel[role="warning"] { color: @warning; font-size: 12px; }

QLineEdit { background: @base; color: @text; border: 1px solid @borderStrong; border-radius: 6px;
            padding: 0 8px; min-height: 26px; max-height: 26px; selection-background-color: @accent; }
QLineEdit:hover { border-color: @faint; }
QLineEdit:focus { border-color: @accent; }
QLineEdit:disabled { color: @faint; background: @chrome; border-color: @border; }
QLineEdit[bare="true"], QLineEdit[bare="true"]:hover, QLineEdit[bare="true"]:focus { border: none; background: transparent; }

QPlainTextEdit, QTextBrowser { background: @base; color: @text; border: none; }
QPlainTextEdit[code="true"] { background: @base; border: 1px solid @border; border-radius: 6px; padding: 4px; }

QListView { background: transparent; border: none; outline: none; }
QScrollArea { background: transparent; border: none; }
QScrollArea > QWidget > QWidget#content { background: transparent; }

QSplitter::handle { background: @border; }
QSplitter::handle:hover, QSplitter::handle:pressed { background: @accent; }

QScrollBar { background: transparent; border: none; }
QScrollBar:vertical { width: 10px; margin: 0; }
QScrollBar:horizontal { height: 10px; margin: 0; }
QScrollBar::handle { background: @borderStrong; border-radius: 3px; }
QScrollBar::handle:hover { background: @faint; }
QScrollBar::handle:vertical { min-height: 28px; margin: 2px 2px 2px 2px; }
QScrollBar::handle:horizontal { min-width: 28px; margin: 2px 2px 2px 2px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QAbstractScrollArea::corner { background: transparent; }

QMenu { background: @popover; color: @text; border: 1px solid @borderStrong; border-radius: 8px; padding: 4px; }
QMenu::item { padding: 5px 24px 5px 10px; border-radius: 5px; background: transparent; }
QMenu::item:selected { background: @active; }
QMenu::item:disabled { color: @faint; }
QMenu::separator { height: 1px; background: @border; margin: 4px 2px; }
QMenu::icon { padding-left: 8px; }

QDialog { background: @popover; }
QMessageBox { background: @popover; }
)css");
  const Colors &c = colors_;
  // longer names first: "@border" is a prefix of "@borderStrong"
  const QList<QPair<QString, QColor>> values = {
      {QStringLiteral("@borderStrong"), c.borderStrong}, {QStringLiteral("@border"), c.border},
      {QStringLiteral("@popover"), c.popover},           {QStringLiteral("@canvas"), c.canvas},
      {QStringLiteral("@chrome"), c.chrome},             {QStringLiteral("@base"), c.base},
      {QStringLiteral("@active"), c.active},             {QStringLiteral("@accent"), c.accent},
      {QStringLiteral("@muted"), c.muted},               {QStringLiteral("@faint"), c.faint},
      {QStringLiteral("@danger"), c.danger},             {QStringLiteral("@warning"), c.warning},
      {QStringLiteral("@text"), c.text}};
  for (const auto &v : values)
    css.replace(v.first, v.second.name());
  return css;
}

QColor Theme::jobState(const QString &state) {
  const Colors &c = colors();
  if (state == QLatin1String("completed"))
    return c.success;
  if (state == QLatin1String("failed"))
    return c.danger;
  if (state == QLatin1String("running"))
    return c.accent;
  if (state == QLatin1String("queued"))
    return c.warning;
  return c.faint;
}

QString Theme::jobStateIcon(const QString &state) {
  if (state == QLatin1String("completed"))
    return QStringLiteral("circle-check");
  if (state == QLatin1String("failed"))
    return QStringLiteral("circle-alert");
  if (state == QLatin1String("running"))
    return QStringLiteral("loader-circle");
  if (state == QLatin1String("queued"))
    return QStringLiteral("clock");
  return QStringLiteral("circle-x");
}

QColor Theme::logLevel(const QString &level) {
  const Colors &c = colors();
  if (level == QLatin1String("error"))
    return c.danger;
  if (level == QLatin1String("warning"))
    return c.warning;
  return c.faint;
}

QColor Theme::lineState(const QString &status, bool missing) {
  const Colors &c = colors();
  if (missing)
    return c.danger;
  if (status == QLatin1String("processed"))
    return c.success;
  if (status == QLatin1String("edits-pending") || status == QLatin1String("corrections-pending") ||
      status == QLatin1String("processing-required"))
    return c.warning;
  return c.faint;
}

// The state is told by the shape of the icon as well as by its colour.
QString Theme::lineStateIcon(const QString &status, bool missing) {
  if (missing)
    return QStringLiteral("circle-alert");
  if (status == QLatin1String("processed"))
    return QStringLiteral("circle-check");
  if (status == QLatin1String("edits-pending") || status == QLatin1String("corrections-pending") ||
      status == QLatin1String("processing-required"))
    return QStringLiteral("circle-dot");
  return QStringLiteral("circle-dashed");
}

QColor Theme::productState(const QString &status) {
  const Colors &c = colors();
  if (status == QLatin1String("outdated"))
    return c.danger;
  if (status == QLatin1String("pending"))
    return c.warning;
  return c.faint;
}

namespace icons {

QString resolve(const QString &name) {
  static const QHash<QString, QString> names = {
      {QStringLiteral("home"), QStringLiteral("house")},
      {QStringLiteral("terrain"), QStringLiteral("mountain")},
      {QStringLiteral("cube"), QStringLiteral("box")},
      {QStringLiteral("edit"), QStringLiteral("pencil")},
      {QStringLiteral("code"), QStringLiteral("square-terminal")},
      {QStringLiteral("extension"), QStringLiteral("puzzle")},
      {QStringLiteral("folderOpen"), QStringLiteral("folder-open")},
      {QStringLiteral("close"), QStringLiteral("x")},
      {QStringLiteral("add"), QStringLiteral("plus")},
      {QStringLiteral("tune"), QStringLiteral("sliders-horizontal")},
      {QStringLiteral("sweep"), QStringLiteral("wand-sparkles")},
      {QStringLiteral("openInNew"), QStringLiteral("external-link")},
      {QStringLiteral("undo"), QStringLiteral("undo-2")},
      {QStringLiteral("redo"), QStringLiteral("redo-2")},
      {QStringLiteral("split"), QStringLiteral("columns-2")},
      {QStringLiteral("dashboard"), QStringLiteral("panel-left")},
      {QStringLiteral("refresh"), QStringLiteral("refresh-cw")},
      {QStringLiteral("help"), QStringLiteral("circle-question-mark")}};
  return names.value(name, name);
}

QPixmap pixmap(const QString &name, int size, const QColor &color, qreal devicePixelRatio) {
  static QHash<QString, QPixmap> cache;
  const QString key = QStringLiteral("%1/%2/%3/%4").arg(name).arg(size).arg(color.rgba()).arg(devicePixelRatio);
  const auto found = cache.constFind(key);
  if (found != cache.constEnd())
    return *found;
  static QHash<QString, QByteArray> sources;
  QByteArray svg = sources.value(name);
  if (svg.isEmpty()) {
    QFile file(QStringLiteral(":/mbstudio/icons/%1.svg").arg(resolve(name)));
    if (!file.open(QIODevice::ReadOnly)) {
      qWarning("MB-Studio: unknown icon %s", qPrintable(name));
      file.setFileName(QStringLiteral(":/mbstudio/icons/square.svg"));
      if (!file.open(QIODevice::ReadOnly))
        return QPixmap();
    }
    svg = file.readAll();
    svg.replace("stroke-width=\"2\"", "stroke-width=\"1.75\"");
    sources.insert(name, svg);
  }
  svg.replace("currentColor", color.name().toLatin1());
  QPixmap out(QSize(size, size) * devicePixelRatio);
  out.fill(Qt::transparent);
  {
    QSvgRenderer renderer(svg);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setOpacity(color.alphaF());
    renderer.render(&painter);
  }
  out.setDevicePixelRatio(devicePixelRatio);
  if (cache.size() > 2000)  // many colours and sizes only after many theme changes
    cache.clear();
  cache.insert(key, out);
  return out;
}

void paint(QPainter *painter, const QRectF &rect, const QString &name, const QColor &color, qreal rotation) {
  const QPixmap image = pixmap(name, qRound(rect.width()), color, painter->device()->devicePixelRatioF());
  if (rotation == 0.0) {
    painter->drawPixmap(rect.topLeft(), image);
    return;
  }
  painter->save();
  painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
  painter->translate(rect.center());
  painter->rotate(rotation);
  painter->drawPixmap(QPointF(-rect.width() / 2.0, -rect.height() / 2.0), image);
  painter->restore();
}

}  // namespace icons

}  // namespace mbstudio::ui
