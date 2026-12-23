# raye-gamebar: the game bar (Win+G).

find_package(LayerShellQt REQUIRED)

# What the bar reads and says, without any window: shared with the tests.
add_library(raye-gamebar-core STATIC src/gamestats.cpp src/barstate.cpp src/watched.cpp)
target_include_directories(raye-gamebar-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(raye-gamebar-core PUBLIC Qt6::Core)

add_executable(raye-gamebar src/main.cpp src/gamebar.cpp)
target_link_libraries(raye-gamebar PRIVATE
    raye-gamebar-core
    Qt6::Gui Qt6::Widgets Qt6::Quick Qt6::DBus
    KF6::GlobalAccel KF6::I18n KF6::I18nQml
    LayerShellQt::Interface)

set(RAYE_GAMEBAR_QML Main BarButton GameBarPanel LevelRow Sound)
set(_raye_gamebar_files "")
foreach(_name IN LISTS RAYE_GAMEBAR_QML)
    set_source_files_properties(qml/${_name}.qml PROPERTIES QT_RESOURCE_ALIAS ${_name}.qml)
    list(APPEND _raye_gamebar_files qml/${_name}.qml)
endforeach()
qt_add_qml_module(raye-gamebar
    URI org.raye.shell.gamebar
    NO_PLUGIN
    QML_FILES ${_raye_gamebar_files})

install(TARGETS raye-gamebar ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
configure_file(org.raye.gamebar.desktop.in ${CMAKE_CURRENT_BINARY_DIR}/org.raye.gamebar.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.raye.gamebar.desktop DESTINATION ${KDE_INSTALL_APPDIR})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
