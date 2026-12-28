# GUI library: a thin layer over pingala_core. Tests link it too.
if(WIN32)
    set(PINGALA_SCREEN_AWAKE screenawake_windows.cpp)
else()
    set(PINGALA_SCREEN_AWAKE screenawake_linux.cpp)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    find_package(X11 REQUIRED)
endif()
add_library(pingala_gui STATIC
    alarms.h alarms.cpp
    alarmsound.h alarmsound.cpp
    appsettings.h appsettings.cpp
    datatable.h datatable.cpp
    dialogs.h dialogs.cpp
    formdialog.h formdialog.cpp
    historydialog.h historydialog.cpp
    language.h language.cpp
    mainwindow.h mainwindow.cpp
    mapeditor.h mapeditor.cpp
    mapitems.h mapitems.cpp
    mapscene.h mapscene.cpp
    mapview.h mapview.cpp
    nodelistdialog.h nodelistdialog.cpp
    nodeicons.h nodeicons.cpp
    pictureshift.h pictureshift.cpp
    pingdialog.h pingdialog.cpp
    propertiesdialog.h propertiesdialog.cpp
    screenawake.h screenawake.cpp ${PINGALA_SCREEN_AWAKE}
    screenkeeper.h screenkeeper.cpp
    screensaver.h screensaver.cpp
    settingsdialog.h settingsdialog.cpp
    soundbutton.h soundbutton.cpp
    statusline.h statusline.cpp
    statetext.h statetext.cpp
    theme.h theme.cpp
    toggleswitch.h toggleswitch.cpp
    updater.h updater.cpp
    webserver.h webserver.cpp
)
target_include_directories(pingala_gui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(pingala_gui PUBLIC pingala_core pingala_net Qt6::Widgets Qt6::Multimedia
                      PRIVATE Qt6::Network)
# Where the program finds the help when it is not installed.
target_compile_definitions(pingala_gui PRIVATE
    PINGALA_BUILD_HELP_FILE="${PROJECT_BINARY_DIR}/help/help.html")
if(NOT WIN32)
    target_link_libraries(pingala_gui PRIVATE Qt6::DBus X11::X11)
endif()

# The built-in alarm sounds, made by res/sounds/make_sounds.py.
qt_add_resources(pingala_gui sounds
    PREFIX "/sounds"
    BASE ${PROJECT_SOURCE_DIR}/res/sounds
    FILES ${PROJECT_SOURCE_DIR}/res/sounds/fall.wav ${PROJECT_SOURCE_DIR}/res/sounds/rise.wav
          ${PROJECT_SOURCE_DIR}/res/sounds/warning.wav
)

# Translations: every translations/pingala_<code>.ts is compiled to .qm and
# embedded under :/i18n. "cmake --build build --target pingala_gui_lupdate"
# refreshes the .ts files from the sources. English is the language of the
# code and has no file. Strings come from the core library too, so the sources
# are listed here.
file(GLOB PINGALA_TRANSLATED_SOURCES CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/core/*.h ${PROJECT_SOURCE_DIR}/src/core/*.cpp
    ${PROJECT_SOURCE_DIR}/src/net/*.h ${PROJECT_SOURCE_DIR}/src/net/*.cpp
    ${PROJECT_SOURCE_DIR}/src/gui/*.h ${PROJECT_SOURCE_DIR}/src/gui/*.cpp
    ${PROJECT_SOURCE_DIR}/src/app/*.cpp
)
file(GLOB PINGALA_TS_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/translations/pingala_*.ts)
qt_add_translations(pingala_gui
    SOURCES ${PINGALA_TRANSLATED_SOURCES}
    TS_FILES ${PINGALA_TS_FILES}
    RESOURCE_PREFIX "/i18n"
)
