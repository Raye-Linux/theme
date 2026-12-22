# Link time optimisation makes every test program take about as long to link as
# the shell itself, and nobody installs a test. Call this last in a tree: what
# is in a folder named tests or autotests links without it. What ships keeps it.
function(raye_tests_without_lto dir)
    get_filename_component(_name ${dir} NAME)
    if(_name MATCHES "^(auto)?tests$")
        get_property(_targets DIRECTORY ${dir} PROPERTY BUILDSYSTEM_TARGETS)
        foreach(_target IN LISTS _targets)
            get_target_property(_type ${_target} TYPE)
            if(_type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|MODULE_LIBRARY)$")
                target_link_options(${_target} PRIVATE -fno-lto)
            endif()
        endforeach()
    endif()
    get_property(_subdirs DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
    foreach(_sub IN LISTS _subdirs)
        raye_tests_without_lto(${_sub})
    endforeach()
endfunction()
