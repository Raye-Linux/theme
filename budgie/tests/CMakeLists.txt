# Tests of raye-budgie: the sign-in entry, the panel layout (every
# applet it names has its own section and a plugin id) and the wallpaper
# override, checked against the Raye wallpaper that really ships.

add_test(NAME budgie-package
    COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/test_budgie_package.sh
            ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set_tests_properties(budgie-package PROPERTIES TIMEOUT 60)
