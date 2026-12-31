add_library(tokeicore STATIC
  types.h
  duration.cpp duration.h
  config.cpp config.h
  sites.cpp sites.h
  rules.cpp rules.h
  privacy.cpp privacy.h
  classifier.cpp classifier.h
  procinfo.cpp procinfo.h
  tracker.cpp tracker.h
  store.cpp store.h
  aggregate.cpp aggregate.h
  report.cpp report.h
  wakatime.cpp wakatime.h
  island_cards.cpp island_cards.h
  native_frame.cpp native_frame.h
)
target_include_directories(tokeicore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tokeicore PUBLIC Qt6::Core SQLite::SQLite3 HxUi::UpdateCore)
target_compile_definitions(tokeicore PUBLIC
  HX_TOKEI_VERSION="${PROJECT_VERSION}"
  HX_TOKEI_RULES_DIR="${CMAKE_INSTALL_FULL_DATADIR}/hx-tokei/rules"
  HX_TOKEI_SOURCE_RULES="${PROJECT_SOURCE_DIR}/rules/default.json")
target_compile_options(tokeicore PUBLIC -Wall -Wextra)
