# raye-holiday-icons: the hat on Raye's own icons, on the days of
# org.raye.start's christmasdates.js. The units are enabled by links in the
# package (debian/raye-shell.links).

add_executable(raye-holiday-icons raye-holiday-icons.cpp)
install(TARGETS raye-holiday-icons DESTINATION ${CMAKE_INSTALL_PREFIX}/libexec)
install(FILES raye-holiday-icons.service raye-holiday-icons.timer
    DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/system)
install(FILES raye-holiday-icons-refresh.service raye-holiday-icons-refresh.path
    DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR})

if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME holidayicons COMMAND ${Python3_EXECUTABLE} -B
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_holiday_icons.py $<TARGET_FILE:raye-holiday-icons>)
    set_tests_properties(holidayicons PROPERTIES TIMEOUT 60)
endif()
