set(suites tracker rules sites aggregate privacy wakatime island native procinfo store)
foreach(name ${suites})
  add_executable(tst_${name} tst_${name}.cpp test_util.h)
  target_link_libraries(tst_${name} PRIVATE tokeicore Qt6::Test)
  add_test(NAME ${name} COMMAND tst_${name})
  set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TZ=Asia/Shanghai")
endforeach()

add_test(NAME simulate_e2e
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/simulate_e2e.sh $<TARGET_FILE:hx-tokeid> $<TARGET_FILE:hx-tokei>
          ${PROJECT_SOURCE_DIR}/fixtures ${CMAKE_CURRENT_BINARY_DIR}/e2e)

# packaging/install-appimage.sh with fake AppImages and the shared script of the pinned HX-UI-Qt
add_executable(fake_appimage fake_appimage.cpp)
target_compile_definitions(fake_appimage PRIVATE FAKE_APPIMAGE_SH="${CMAKE_CURRENT_SOURCE_DIR}/fake_appimage.sh")
add_test(NAME install_appimage
  COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_install_appimage.sh $<TARGET_FILE:fake_appimage> ${HXUI_APPIMAGE_INSTALL_SCRIPT})
