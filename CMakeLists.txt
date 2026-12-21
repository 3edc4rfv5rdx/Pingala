cmake_minimum_required(VERSION 3.22)

# The only version source is build_number.txt.
set(PINGALA_BUILD_FILE "${CMAKE_CURRENT_SOURCE_DIR}/build_number.txt")
file(STRINGS "${PINGALA_BUILD_FILE}" PINGALA_VERSION_LINE REGEX "^version=")
string(REGEX REPLACE "^version=" "" PINGALA_VERSION "${PINGALA_VERSION_LINE}")
file(STRINGS "${PINGALA_BUILD_FILE}" PINGALA_BUILD_DATE_LINE REGEX "^build_date=")
string(REGEX REPLACE "^build_date=" "" PINGALA_BUILD_DATE "${PINGALA_BUILD_DATE_LINE}")
if(NOT PINGALA_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "build_number.txt: no valid 'version=X.Y.Z' line")
endif()
# Re-run configure when the build number changes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PINGALA_BUILD_FILE}")

project(pingala VERSION ${PINGALA_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
elseif(MSVC)
    add_compile_options(/W4 /utf-8)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network Multimedia LinguistTools Test)
qt_standard_project_setup()
# The install leaves the program's library path alone: linuxdeploy writes its
# own into the AppImage.
set(CMAKE_SKIP_INSTALL_RPATH ON)

enable_testing()

# The installed layout, as the AppImage carries it.
include(GNUInstallDirs)
# The help gets the version in its heading.
file(GLOB PINGALA_HELP_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/help/*.html")
foreach(help_file IN LISTS PINGALA_HELP_FILES)
    get_filename_component(help_name "${help_file}" NAME)
    configure_file("${help_file}" "${PROJECT_BINARY_DIR}/help/${help_name}" @ONLY)
endforeach()
install(DIRECTORY ${PROJECT_BINARY_DIR}/help/ DESTINATION ${CMAKE_INSTALL_DATADIR}/pingala/help)
install(FILES res/pingala.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES res/pingala.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

add_subdirectory(src/core)
add_subdirectory(src/net)
add_subdirectory(src/gui)
add_subdirectory(src/app)
add_subdirectory(tests)
