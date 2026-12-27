cmake_minimum_required(VERSION 3.21)
project(hx-tokei VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(HX_TOKEI_TESTS "Build QtTest suites" ON)
option(HX_TOKEI_WAYLAND "Idle detection through ext-idle-notify-v1" ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core DBus)
find_package(SQLite3 REQUIRED)
include(GNUInstallDirs)

add_subdirectory(src/core)
add_subdirectory(src/daemon)
add_subdirectory(src/cli)

install(FILES rules/default.json DESTINATION ${CMAKE_INSTALL_DATADIR}/hx-tokei/rules)

if(HX_TOKEI_TESTS)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  enable_testing()
  add_subdirectory(tests)
endif()
