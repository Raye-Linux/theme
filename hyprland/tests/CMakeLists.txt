# Tests of raye-hyprland: the decisions (hyprlogic.js), the link to
# Hyprland against a stand-in for its sockets, and the session (its
# settings parsed by the Hyprland of the build, every Windows key bound).

find_program(QMLTESTRUNNER NAMES qmltestrunner
    HINTS ${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS} /usr/lib/qt6/bin REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_test(NAME hyprlogic COMMAND ${QMLTESTRUNNER} -input ${CMAKE_CURRENT_SOURCE_DIR}/tst_hyprlogic.qml)
set_tests_properties(hyprlogic PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QML_XHR_ALLOW_FILE_READ=1")

add_executable(tst_hyprland tst_hyprland.cpp ../shell/src/hyprland.cpp)
set_target_properties(tst_hyprland PROPERTIES AUTOMOC ON)
target_include_directories(tst_hyprland PRIVATE ../shell/src)
target_link_libraries(tst_hyprland PRIVATE Qt6::Test Qt6::Network Qt6::Qml)
add_test(NAME hyprland-ipc COMMAND tst_hyprland)
set_tests_properties(hyprland-ipc PROPERTIES TIMEOUT 60)

add_test(NAME hyprland-session
    COMMAND ${Python3_EXECUTABLE} -m pytest -q -p no:cacheprovider ${CMAKE_CURRENT_SOURCE_DIR}/test_session.py)
set_tests_properties(hyprland-session PROPERTIES TIMEOUT 300 ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")

add_executable(tst_titlebar tst_titlebar.cpp)
target_link_libraries(tst_titlebar PRIVATE rayetitlebar-logic Qt6::Test KF6::ConfigCore)
target_compile_definitions(tst_titlebar PRIVATE RAYE_RAYERC="${CMAKE_CURRENT_SOURCE_DIR}/../../style/kstyle/rayerc")
add_test(NAME hyprland-titlebar COMMAND tst_titlebar)
set_tests_properties(hyprland-titlebar PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_views tst_views.cpp ../shell/src/views.cpp)
set_target_properties(tst_views PROPERTIES AUTOMOC ON)
target_include_directories(tst_views PRIVATE ../shell/src)
target_link_libraries(tst_views PRIVATE Qt6::Test Qt6::Gui Qt6::Qml KF6::ConfigCore)
add_test(NAME hyprland-wallpaper COMMAND tst_views)

add_executable(tst_popuplayer tst_popuplayer.cpp ../shell/src/popuplayer.cpp ../shell/src/popuplayer.h)
set_target_properties(tst_popuplayer PROPERTIES AUTOMOC ON)
target_include_directories(tst_popuplayer PRIVATE ../shell/src)
target_link_libraries(tst_popuplayer PRIVATE Qt6::Test Qt6::Gui LayerShellQt::Interface)
add_test(NAME hyprland-popups COMMAND tst_popuplayer)
set_tests_properties(hyprland-popups PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_test(NAME hyprland-single-instance
    COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/single-instance.sh $<TARGET_FILE:raye-hypr-shell>)
set_tests_properties(hyprland-single-instance PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
