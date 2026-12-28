#------------------------------------------------------------------------------
#    MB-Studio:  src/mbstudio/tests/qtui/CMakeLists.txt
#
#    Tests of the user interface layer: view models against fake and real
#    services, and the main window with every page, driven offscreen.
#------------------------------------------------------------------------------

find_package(Qt6 COMPONENTS Test REQUIRED)

add_executable(mbstudio_qtui_test QtUiTest.cpp)
set_target_properties(mbstudio_qtui_test PROPERTIES AUTOMOC ON)
target_link_libraries(mbstudio_qtui_test PRIVATE
  mbstudio_qtui_core mbstudio_mbsystem_core mbstudio_project_core Qt6::Test)
target_compile_definitions(mbstudio_qtui_test PRIVATE
  MBSTUDIO_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
  MBSTUDIO_TOOL_DIR="${CMAKE_BINARY_DIR}/src/utilities"
  MBSTUDIO_SCREENSHOT_DIR="${CMAKE_CURRENT_BINARY_DIR}/screenshots")
add_test(NAME mbstudio_qtui_test COMMAND mbstudio_qtui_test)
mb_set_test_environment(mbstudio_qtui_test)

# Run headless against the plugins of the Qt installation used for the build.
# QT_FORCE_STDERR_LOGGING: on Windows Qt otherwise sends its messages to the
# debugger when no console window is attached (as on CI), hiding failures.
set(_qt_env "QT_QPA_PLATFORM=offscreen" "QT_FORCE_STDERR_LOGGING=1")
if(DEFINED QT6_INSTALL_PREFIX)
  list(APPEND _qt_env "QT_PLUGIN_PATH=${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
endif()
set_property(TEST mbstudio_qtui_test APPEND PROPERTY ENVIRONMENT "${_qt_env}")
message(STATUS "MB-Studio UI test Qt plugins: ${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
