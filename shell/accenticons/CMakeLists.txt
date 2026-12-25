# Raye's icons follow the accent colour. raye-icons writes the violet ones
# again in the account's accent, once, when the accent or an icon package
# changes; the path unit starts it. Nothing runs when a program opens.

add_library(rayeaccenticons STATIC recolour.cpp overlay.cpp lookaccent.cpp onecolor.cpp iconstyle.cpp distance.cpp)
target_include_directories(rayeaccenticons PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rayeaccenticons PUBLIC Qt6::Gui)

add_executable(raye-icons main.cpp)
target_link_libraries(raye-icons PRIVATE rayeaccenticons Qt6::DBus KF6::ConfigCore)
install(TARGETS raye-icons DESTINATION ${CMAKE_INSTALL_PREFIX}/libexec)
install(FILES raye-icons.service raye-icons.path raye-icons.timer DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR})

if(BUILD_TESTING)
    add_executable(tst_accenticons tests/tst_accenticons.cpp)
    target_link_libraries(tst_accenticons PRIVATE rayeaccenticons Qt6::Test)
    target_compile_definitions(tst_accenticons PRIVATE RAYE_ICONS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../icons" RAYE_LOOKS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../looks")
    add_test(NAME raye_shell_accenticons COMMAND tst_accenticons)
endif()
