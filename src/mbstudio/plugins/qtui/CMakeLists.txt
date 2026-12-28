#------------------------------------------------------------------------------
#    MB-Studio:  src/mbstudio/plugins/qtui/CMakeLists.txt
#
#    The Qt 6 Widgets user interface plugin, written in C++ only (no QML and
#    no .ui files). Layers:
#      viewmodels/  adapters between the kernel services and the interface;
#                   they hold all state and know no widgets
#      widgets/     the theme, the controls, the pages and the main window
#      icons/       Lucide icons (https://lucide.dev, see icons/LICENSE)
#    The view models, widgets and resources form an object library shared by
#    the plugin and its tests.
#------------------------------------------------------------------------------

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

add_library(mbstudio_qtui_core OBJECT
  QtFrontend.cpp
  viewmodels/AppController.cpp
  viewmodels/FormatListModel.cpp
  viewmodels/GridViewModel.cpp
  viewmodels/JobListModel.cpp
  viewmodels/LogModel.cpp
  viewmodels/ProcessingViewModel.cpp
  viewmodels/ProjectViewModel.cpp
  viewmodels/SceneRenderer.cpp
  viewmodels/SoundingEditorModel.cpp
  viewmodels/SwathViewModel.cpp
  viewmodels/TerrainViewModel.cpp
  viewmodels/ToolsViewModel.cpp
  viewmodels/Translator.cpp
  viewmodels/VariantListModel.cpp
  viewmodels/WorkspaceModel.cpp
  widgets/CanvasPages.cpp
  widgets/CommandPalette.cpp
  widgets/Controls.cpp
  widgets/Dialogs.cpp
  widgets/Dock.cpp
  widgets/DocumentArea.cpp
  widgets/EditorViews.cpp
  widgets/InfoPages.cpp
  widgets/Inspector.cpp
  widgets/ListView.cpp
  widgets/MainWindow.cpp
  widgets/MapView.cpp
  widgets/Sidebar.cpp
  widgets/TerrainView.cpp
  widgets/Theme.cpp
  widgets/TrackPlot.cpp
  widgets/WindowChrome.cpp
  qtui.qrc)
set_target_properties(mbstudio_qtui_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(mbstudio_qtui_core PUBLIC cxx_std_17)
target_include_directories(mbstudio_qtui_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(mbstudio_qtui_core PUBLIC
  MBSTUDIO_VERSION="${MBSTUDIO_VERSION}")
target_link_libraries(mbstudio_qtui_core PUBLIC
  mbstudio_kernel Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Concurrent)

mbstudio_add_plugin(mbstudio_plugin_qtui qtui QtUiPlugin.cpp)
target_link_libraries(mbstudio_plugin_qtui PRIVATE mbstudio_qtui_core)

# The licence of the icons goes with the application.
install(FILES icons/LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/mbstudio RENAME LICENSE-lucide-icons.txt)

# Translation catalogues must cover every tr() text of the sources.
if(buildTests)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME mbstudio_translations_test
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/i18n/check_translations.py"
                     "${CMAKE_CURRENT_SOURCE_DIR}")
  endif()
endif()
