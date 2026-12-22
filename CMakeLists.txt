cmake_minimum_required(VERSION 3.21)
project(ImprovToolkit VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Multimedia)

# Sources contain UTF-8 text (♭, ♯, –) in string literals.
if(MSVC)
  add_compile_options(/utf-8)
endif()

# Music logic + synth/sequencer: no widgets or audio device, so it can be unit tested headless.
add_library(improvcore STATIC
  src/theory.cpp
  src/progressions.cpp
  src/generator.cpp
  src/synth.cpp
  src/rhythm.cpp
  src/practicelog.cpp
  src/songs.cpp
  src/melody.cpp
  src/setlist.cpp
  src/scales.cpp
)
target_include_directories(improvcore PUBLIC src)
target_link_libraries(improvcore PUBLIC Qt6::Core Qt6::Multimedia)
# Songs are plain-text files in songs/, built into the app (new files are picked up on the next build).
file(GLOB SONG_FILES CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} songs/*.txt)
qt_add_resources(improvcore "songs" PREFIX "/songs" BASE songs FILES ${SONG_FILES} songs/README.md)

# Everything except main() so the UI can be smoke-tested.
add_library(improvui STATIC
  src/audioengine.cpp
  src/beatwidget.cpp
  src/rhythmwidget.cpp
  src/keycoveragewidget.cpp
  src/historydialog.cpp
  src/mainwindow.cpp
  src/designs/session.cpp
  src/designs/leadsheet.cpp
  src/designs/routine.cpp
)
target_link_libraries(improvui PUBLIC improvcore Qt6::Widgets Qt6::Multimedia)
qt_add_resources(improvui "ui_icons" PREFIX "/ui" BASE resources FILES
  resources/arrow-up.png resources/arrow-down.png resources/arrow-up-off.png resources/arrow-down-off.png
  resources/dark-arrow-up.png resources/dark-arrow-down.png resources/dark-arrow-up-off.png resources/dark-arrow-down-off.png
  resources/fonts/NotoMusic-Regular.ttf)

add_executable(improv-toolkit src/main.cpp)
target_link_libraries(improv-toolkit PRIVATE improvui)
# A proper app on each platform: no console window on Windows, an .app bundle on macOS.
set_target_properties(improv-toolkit PROPERTIES
  WIN32_EXECUTABLE TRUE
  MACOSX_BUNDLE TRUE
  MACOSX_BUNDLE_BUNDLE_NAME "Improv Toolkit"
  MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.improv-toolkit"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(improvcore PRIVATE -Wall -Wextra)
  target_compile_options(improvui PRIVATE -Wall -Wextra)
endif()

include(GNUInstallDirs)
install(TARGETS improv-toolkit
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  BUNDLE DESTINATION .)

option(IMPROV_BUILD_TESTS "Build unit tests" ON)
if(IMPROV_BUILD_TESTS)
  enable_testing()
  find_package(Qt6 REQUIRED COMPONENTS Test)
  add_executable(test_core tests/test_core.cpp)
  target_link_libraries(test_core PRIVATE improvcore Qt6::Test)
  add_test(NAME test_core COMMAND test_core)

  add_executable(test_synth tests/test_synth.cpp)
  target_link_libraries(test_synth PRIVATE improvcore Qt6::Test)
  add_test(NAME test_synth COMMAND test_synth)

  add_executable(test_ui tests/test_ui.cpp)
  target_link_libraries(test_ui PRIVATE improvui Qt6::Test)
  add_test(NAME test_ui COMMAND test_ui)
  set_tests_properties(test_ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

  add_executable(test_leadsheet tests/test_leadsheet.cpp)
  target_link_libraries(test_leadsheet PRIVATE improvui Qt6::Test)
  add_test(NAME test_leadsheet COMMAND test_leadsheet)
  set_tests_properties(test_leadsheet PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
