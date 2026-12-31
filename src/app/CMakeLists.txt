add_executable(pingala main.cpp systemend.h systemend.cpp)
# On Windows a program with windows only, opened without a console.
set_target_properties(pingala PROPERTIES WIN32_EXECUTABLE TRUE)
target_link_libraries(pingala PRIVATE pingala_gui)
install(TARGETS pingala RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
