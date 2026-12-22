# Registers each test function of the Qt Test executable 'name' with CTest
# as a test of its own, name.function, so that CTest reports them one by one
# and runs them side by side (ctest -j). The functions are read from the
# "private slots:" of name.cpp, but for those of data (_data) and the ones
# Qt Test calls itself; editing the file configures again. Each runs with a
# HOME and a TMPDIR of its own, so that settings and files written by tests
# running at once never meet. 'ARGN' is more of their environment.
function(pingala_register_test_functions name)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                 ${CMAKE_CURRENT_SOURCE_DIR}/${name}.cpp)
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/${name}.cpp source)
    set(functions)
    string(FIND "${source}" "private slots:" start)
    if(start GREATER -1)
        string(SUBSTRING "${source}" ${start} -1 section)
        string(FIND "${section}" "\n};" end)
        if(end GREATER -1)
            string(SUBSTRING "${section}" 0 ${end} section)
        endif()
        string(REGEX MATCHALL "\n    void [A-Za-z0-9_]+\\(\\)" found "${section}")
        foreach(match IN LISTS found)
            string(REGEX REPLACE "\n    void ([A-Za-z0-9_]+)\\(\\)" "\\1" slot_name "${match}")
            if(NOT slot_name MATCHES "_data$"
               AND NOT slot_name MATCHES "^(init|cleanup|initTestCase|cleanupTestCase)$")
                list(APPEND functions ${slot_name})
            endif()
        endforeach()
    endif()
    if(NOT functions)
        message(FATAL_ERROR "${name}.cpp: no test functions found under private slots:")
    endif()
    foreach(slot_name IN LISTS functions)
        set(test ${name}.${slot_name})
        set(home ${CMAKE_CURRENT_BINARY_DIR}/sandbox/${test})
        file(MAKE_DIRECTORY ${home}/tmp)
        add_test(NAME ${test} COMMAND ${name} ${slot_name})
        set(environment "HOME=${home}" "TMPDIR=${home}/tmp" ${ARGN})
        set_tests_properties(${test} PROPERTIES ENVIRONMENT "${environment}")
    endforeach()
endfunction()

# One Qt Test executable per test file, its functions registered with CTest.
function(pingala_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE pingala_core Qt6::Test)
    pingala_register_test_functions(${name})
endfunction()

# The same for tests that need the GUI library; they run without a display.
function(pingala_add_gui_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE pingala_core Qt6::Test pingala_gui)
    pingala_register_test_functions(${name} "QT_QPA_PLATFORM=offscreen")
endfunction()

pingala_add_test(test_networkmap)
pingala_add_test(test_mapedit)
pingala_add_test(test_mapset)
pingala_add_test(test_statetracker)
pingala_add_test(test_alarmtracker)
pingala_add_test(test_screenschedule)
pingala_add_test(test_history)
pingala_add_test(test_updatecheck)
pingala_add_test(test_monitor)
target_link_libraries(test_monitor PRIVATE pingala_net)
pingala_add_test(test_hostping)
target_link_libraries(test_hostping PRIVATE pingala_net)
pingala_add_test(test_scriptnotifier)
target_link_libraries(test_scriptnotifier PRIVATE pingala_net)
pingala_add_gui_test(test_mapview)
pingala_add_gui_test(test_mapeditor)
target_compile_definitions(test_networkmap PRIVATE PINGALA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
