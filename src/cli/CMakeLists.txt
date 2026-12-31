add_executable(hx-tokei main.cpp context.cpp context.h commands.cpp commands.h doctor.cpp native_host.cpp self_test.cpp)
target_link_libraries(hx-tokei PRIVATE tokeicore Qt6::DBus)
install(TARGETS hx-tokei RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
