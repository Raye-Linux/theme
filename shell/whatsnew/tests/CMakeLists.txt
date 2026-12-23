# The decisions (choices, news, readiness), the card driven by clicks against
# a stand-in backend, and the program and its units as systemd uses them.
add_executable(tst_whatsnew tst_whatsnew.cpp)
target_link_libraries(tst_whatsnew PRIVATE raye-whatsnew-core Qt6::Test)
add_test(NAME whatsnew-decisions COMMAND tst_whatsnew)

find_package(Qt6 REQUIRED COMPONENTS QuickTest)
add_executable(tst_whatsnew_card tst_card.cpp)
target_link_libraries(tst_whatsnew_card PRIVATE Qt6::QuickTest Qt6::Qml KF6::I18n KF6::I18nQml)
add_dependencies(tst_whatsnew_card rayeshellplugin)
add_test(NAME whatsnew-card COMMAND tst_whatsnew_card -input ${CMAKE_CURRENT_SOURCE_DIR}/tst_card.qml
    -import ${CMAKE_BINARY_DIR}/qml -import ${RAYE_THEME_QML_DIR})
set_tests_properties(whatsnew-card PROPERTIES TIMEOUT 60 ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;HOME=${CMAKE_CURRENT_BINARY_DIR}/home;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/home/.config;XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/home/.cache")

add_test(NAME whatsnew-program COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tst_program.sh
    $<TARGET_FILE:raye-whatsnew> ${CMAKE_CURRENT_BINARY_DIR}/.. ${RAYE_NEWS_VERSION})
set_tests_properties(whatsnew-program PROPERTIES TIMEOUT 60)
