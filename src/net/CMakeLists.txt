# Network library: sends the requests and keeps the states of the nodes.
if(WIN32)
    set(NETMON_PINGER pinger_windows.cpp)
else()
    set(NETMON_PINGER pinger_linux.cpp)
endif()
add_library(netmon_net STATIC
    localnetwork.h localnetwork.cpp
    monitor.h monitor.cpp
    pinger.h ${NETMON_PINGER}
    scriptnotifier.h scriptnotifier.cpp
)
target_include_directories(netmon_net PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(netmon_net PUBLIC netmon_core PRIVATE Qt6::Network)
if(WIN32)
    target_link_libraries(netmon_net PRIVATE iphlpapi ws2_32)
endif()
