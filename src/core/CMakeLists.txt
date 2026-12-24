# Logic library: the map and all logic. Never QtWidgets.
add_library(pingala_core STATIC
    alarmtracker.h alarmtracker.cpp
    history.h history.cpp
    jsonio.h jsonio.cpp
    mapedit.h mapedit.cpp
    mapset.h mapset.cpp
    networkmap.h networkmap.cpp
    nodestate.h nodestate.cpp
    screenschedule.h screenschedule.cpp
    statetracker.h statetracker.cpp
    syslog.h syslog.cpp
    updatecheck.h updatecheck.cpp
    version.h version.cpp
)
target_include_directories(pingala_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Network: addresses are read as the pinging reads them.
target_link_libraries(pingala_core PUBLIC Qt6::Core PRIVATE Qt6::Network)
# Given to this file alone: the version changes with every build, and would
# compile the whole target again.
set_property(SOURCE version.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    PINGALA_VERSION="${PROJECT_VERSION}" PINGALA_BUILD_DATE="${PINGALA_BUILD_DATE}")
