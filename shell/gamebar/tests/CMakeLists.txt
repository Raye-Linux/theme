foreach(_test gamestats barstate watched)
    add_executable(tst_${_test} tst_${_test}.cpp)
    target_link_libraries(tst_${_test} raye-gamebar-core Qt6::Test)
    add_test(NAME gamebar-${_test} COMMAND tst_${_test})
endforeach()

# the panel itself, on stand-ins for the game and the sound
add_executable(tst_gamebarpanel tst_gamebarpanel.cpp)
target_link_libraries(tst_gamebarpanel PRIVATE Qt6::Test Qt6::Qml Qt6::Quick KF6::I18n KF6::I18nQml)
target_compile_definitions(tst_gamebarpanel PRIVATE
    RAYE_GAMEBAR_TESTS="${CMAKE_CURRENT_SOURCE_DIR}"
    RAYE_LOOKS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../../looks"
    RAYE_SHELL_QML_DIR="${CMAKE_BINARY_DIR}/qml"
    RAYE_THEME_QML_DIR="${RAYE_THEME_QML_DIR}")
add_dependencies(tst_gamebarpanel rayeshellplugin)
add_test(NAME gamebar-panel COMMAND tst_gamebarpanel)
set_tests_properties(gamebar-panel PROPERTIES TIMEOUT 60 ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;HOME=${CMAKE_CURRENT_BINARY_DIR}/home;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/home/.config;XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/home/.cache")
