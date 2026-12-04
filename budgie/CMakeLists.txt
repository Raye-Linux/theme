# Raye on Budgie (raye-budgie): the sign-in entry, the top panel layout
# and the Raye wallpaper for the Budgie desktop. Budgie itself (budgie-
# desktop) is the distro's package; this package only shapes how it looks.

cmake_minimum_required(VERSION 3.22)

project(raye-budgie LANGUAGES NONE)

include(CTest)
include(GNUInstallDirs)

install(PROGRAMS session/raye-budgie-session DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES session/raye-budgie.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
install(FILES panel.ini DESTINATION etc/budgie-desktop)
install(FILES schemas/90_raye-budgie.gschema.override
        DESTINATION ${CMAKE_INSTALL_DATADIR}/glib-2.0/schemas)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
