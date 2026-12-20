add_executable(netmon main.cpp)
# On Windows a program with windows only, opened without a console.
set_target_properties(netmon PROPERTIES WIN32_EXECUTABLE TRUE)
target_link_libraries(netmon PRIVATE netmon_gui)
install(TARGETS netmon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
