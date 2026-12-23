# raye-whatsnew: the small "What is new" card after an update.
#
# RAYE_NEWS_VERSION is the Raye version the points in src/news.cpp are about.
# Change both together, and only for a release that has something to show:
# an update without news leaves them alone, and nobody sees a card.
#
# Nothing runs when there is nothing to show: systemd reads the two files of
# src/choices.h before it starts anything.
set(RAYE_NEWS_VERSION "4.0")

find_package(LayerShellQt REQUIRED)

add_library(raye-whatsnew-core STATIC src/choices.cpp src/news.cpp src/readiness.cpp)
target_include_directories(raye-whatsnew-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(raye-whatsnew-core PRIVATE RAYE_NEWS_VERSION="${RAYE_NEWS_VERSION}")
target_link_libraries(raye-whatsnew-core PUBLIC Qt6::Core KF6::I18n)

add_executable(raye-whatsnew src/main.cpp src/card.cpp)
target_link_libraries(raye-whatsnew PRIVATE
    raye-whatsnew-core
    Qt6::Widgets Qt6::Quick Qt6::DBus
    KF6::I18n KF6::I18nQml KF6::KIOGui
    LayerShellQt::Interface)
qt_add_resources(raye-whatsnew "whatsnew"
    PREFIX /raye/whatsnew BASE qml
    FILES qml/Main.qml qml/NewsCard.qml)

install(TARGETS raye-whatsnew ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
foreach(_unit raye-whatsnew.timer raye-whatsnew.service)
    configure_file(data/${_unit}.in ${CMAKE_CURRENT_BINARY_DIR}/${_unit} @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${_unit} DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR})
endforeach()
install(CODE "
    file(MAKE_DIRECTORY \"\$ENV{DESTDIR}${KDE_INSTALL_FULL_SYSTEMDUSERUNITDIR}/graphical-session.target.wants\")
    file(CREATE_LINK ../raye-whatsnew.timer
        \"\$ENV{DESTDIR}${KDE_INSTALL_FULL_SYSTEMDUSERUNITDIR}/graphical-session.target.wants/raye-whatsnew.timer\" SYMBOLIC)
")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
