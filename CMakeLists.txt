cmake_minimum_required(VERSION 3.21)
project(hx-tokei VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(HX_TOKEI_TESTS "Build QtTest suites" ON)
option(HX_TOKEI_WAYLAND "Idle detection through ext-idle-notify-v1" ON)

# 6.8: the floor of HX-UI-Qt, whose HxUpdateCore (migrateSqlite, swap guard) both programs link
find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus)
find_package(SQLite3 REQUIRED)
include(GNUInstallDirs)

include(FetchContent)
set(HXUI_UPDATE_CORE_ONLY ON CACHE BOOL "HX-Tokei links only HxUi::UpdateCore (no Qt Quick)" FORCE)
FetchContent_Declare(HxUiQt
  GIT_REPOSITORY https://github.com/HengXin666/HX-UI-Qt.git
  GIT_TAG        v0.21.1
  GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(HxUiQt)

add_subdirectory(src/core)
add_subdirectory(src/daemon)
add_subdirectory(src/cli)

install(FILES rules/default.json DESTINATION ${CMAKE_INSTALL_DATADIR}/hx-tokei/rules)
# the shared install / rollback script of the pinned HX-UI-Qt; build-appimage.sh also publishes it with the release
install(PROGRAMS ${HXUI_APPIMAGE_INSTALL_SCRIPT} packaging/hx-tokeid-launch
  DESTINATION ${CMAKE_INSTALL_DATADIR}/hx-tokei/packaging)

if(HX_TOKEI_TESTS)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  enable_testing()
  add_subdirectory(tests)
endif()
