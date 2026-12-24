# Network library: sends the requests and keeps the states of the nodes.
if(WIN32)
    set(PINGALA_PINGER pinger_windows.cpp)
else()
    set(PINGALA_PINGER pinger_linux.cpp)
endif()
add_library(pingala_net STATIC
    hostping.h hostping.cpp
    localnetwork.h localnetwork.cpp
    monitor.h monitor.cpp
    pinger.h ${PINGALA_PINGER}
    scriptnotifier.h scriptnotifier.cpp
    syslogsender.h syslogsender.cpp
)
target_include_directories(pingala_net PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(pingala_net PUBLIC pingala_core PRIVATE Qt6::Network)
if(WIN32)
    target_link_libraries(pingala_net PRIVATE iphlpapi ws2_32)
endif()
