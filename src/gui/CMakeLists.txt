# GUI library: a thin layer over netmon_core. Tests link it too.
add_library(netmon_gui STATIC
    alarms.h alarms.cpp
    appsettings.h appsettings.cpp
    formdialog.h formdialog.cpp
    language.h language.cpp
    mainwindow.h mainwindow.cpp
    mapeditor.h mapeditor.cpp
    mapitems.h mapitems.cpp
    mapscene.h mapscene.cpp
    mapview.h mapview.cpp
    nodeicons.h nodeicons.cpp
    pictureshift.h pictureshift.cpp
    propertiesdialog.h propertiesdialog.cpp
    screenkeeper.h screenkeeper.cpp
    screensaver.h screensaver.cpp
    settingsdialog.h settingsdialog.cpp
    statusline.h statusline.cpp
    statetext.h statetext.cpp
    theme.h theme.cpp
)
target_include_directories(netmon_gui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(netmon_gui PUBLIC netmon_core netmon_net Qt6::Widgets)

# Translations: every translations/netmon_<code>.ts is compiled to .qm and
# embedded under :/i18n. "cmake --build build --target netmon_gui_lupdate"
# refreshes the .ts files from the sources. English is the language of the
# code and has no file. Strings come from the core library too, so the sources
# are listed here.
file(GLOB NETMON_TRANSLATED_SOURCES CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/core/*.h ${PROJECT_SOURCE_DIR}/src/core/*.cpp
    ${PROJECT_SOURCE_DIR}/src/net/*.h ${PROJECT_SOURCE_DIR}/src/net/*.cpp
    ${PROJECT_SOURCE_DIR}/src/gui/*.h ${PROJECT_SOURCE_DIR}/src/gui/*.cpp
)
file(GLOB NETMON_TS_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/translations/netmon_*.ts)
qt_add_translations(netmon_gui
    SOURCES ${NETMON_TRANSLATED_SOURCES}
    TS_FILES ${NETMON_TS_FILES}
    RESOURCE_PREFIX "/i18n"
)
