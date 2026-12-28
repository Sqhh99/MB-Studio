// MB-Studio user interface - the document pages of the central area.
//
// A page is a view on a document object of the workspace model (grid,
// terrain, line, editor) or on the models of the application (map, history,
// programs, ...). Pages hold no state worth keeping: they can be deleted and
// made again at any time (language change, moving a tab).
#pragma once

#include <QWidget>

namespace mbstudio::ui {

class AppController;

// The page for a view name of a workspace contribution; never null.
QWidget *createPage(AppController *app, const QString &view, QObject *document, const QString &argument,
                    QWidget *parent);

// canvas pages (CanvasPages.cpp)
QWidget *createMapPage(AppController *app, QWidget *parent);
QWidget *createGridPage(AppController *app, QObject *document, QWidget *parent);
QWidget *createTerrainPage(AppController *app, QObject *document, QWidget *parent);
QWidget *createEditorPage(AppController *app, QObject *document, QWidget *parent);
QWidget *createFigurePage(AppController *app, const QString &assetId, QWidget *parent);

// information pages (InfoPages.cpp)
QWidget *createStartPage(AppController *app, QWidget *parent);
QWidget *createInspectPage(AppController *app, QObject *document, QWidget *parent);
QWidget *createHistoryPage(AppController *app, QWidget *parent);
QWidget *createProgramsPage(AppController *app, QWidget *parent);
QWidget *createFormatsPage(AppController *app, QWidget *parent);
QWidget *createPluginsPage(AppController *app, QWidget *parent);

}  // namespace mbstudio::ui
