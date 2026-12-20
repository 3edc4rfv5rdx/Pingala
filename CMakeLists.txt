cmake_minimum_required(VERSION 3.22)

# The only version source is build_number.txt.
set(NETMON_BUILD_FILE "${CMAKE_CURRENT_SOURCE_DIR}/build_number.txt")
file(STRINGS "${NETMON_BUILD_FILE}" NETMON_VERSION_LINE REGEX "^version=")
string(REGEX REPLACE "^version=" "" NETMON_VERSION "${NETMON_VERSION_LINE}")
if(NOT NETMON_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "build_number.txt: no valid 'version=X.Y.Z' line")
endif()
# Re-run configure when the build number changes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${NETMON_BUILD_FILE}")

project(netmon VERSION ${NETMON_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
elseif(MSVC)
    add_compile_options(/W4 /utf-8)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network LinguistTools Test)
qt_standard_project_setup()
# The install leaves the program's library path alone: linuxdeploy writes its
# own into the AppImage.
set(CMAKE_SKIP_INSTALL_RPATH ON)

enable_testing()

# The installed layout, as the AppImage carries it.
include(GNUInstallDirs)
install(FILES res/netmon.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES res/netmon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

add_subdirectory(src/core)
add_subdirectory(src/net)
add_subdirectory(src/gui)
add_subdirectory(src/app)
add_subdirectory(tests)
