set(daemon_sources
  main.cpp
  engine.cpp engine.h
  dbus_service.cpp dbus_service.h
  island_provider.cpp island_provider.h
  session_watch.cpp session_watch.h
  waka_sender.cpp waka_sender.h
  simulate.cpp simulate.h
  idle_wayland.h
)

find_package(PkgConfig QUIET)
if(HX_TOKEI_WAYLAND AND PkgConfig_FOUND)
  pkg_check_modules(WAYLAND_CLIENT IMPORTED_TARGET wayland-client)
  find_program(WAYLAND_SCANNER wayland-scanner)
endif()

add_executable(hx-tokeid ${daemon_sources})
target_link_libraries(hx-tokeid PRIVATE tokeicore Qt6::DBus)

if(WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER)
  set(proto ${PROJECT_SOURCE_DIR}/third_party/ext-idle-notify-v1.xml)
  set(gen ${CMAKE_CURRENT_BINARY_DIR}/wl)
  file(MAKE_DIRECTORY ${gen})
  add_custom_command(
    OUTPUT ${gen}/ext-idle-notify-v1-client.h ${gen}/ext-idle-notify-v1-protocol.c
    COMMAND ${WAYLAND_SCANNER} client-header ${proto} ${gen}/ext-idle-notify-v1-client.h
    COMMAND ${WAYLAND_SCANNER} private-code ${proto} ${gen}/ext-idle-notify-v1-protocol.c
    DEPENDS ${proto})
  enable_language(C)
  target_sources(hx-tokeid PRIVATE idle_wayland.cpp ${gen}/ext-idle-notify-v1-client.h ${gen}/ext-idle-notify-v1-protocol.c)
  target_include_directories(hx-tokeid PRIVATE ${gen})
  target_link_libraries(hx-tokeid PRIVATE PkgConfig::WAYLAND_CLIENT)
  target_compile_definitions(hx-tokeid PRIVATE HX_TOKEI_HAVE_WAYLAND=1)
  message(STATUS "hx-tokeid: idle via ext-idle-notify-v1")
else()
  target_sources(hx-tokeid PRIVATE idle_none.cpp)
  message(STATUS "hx-tokeid: no wayland-client, idle detection limited to screen lock")
endif()

install(TARGETS hx-tokeid RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
