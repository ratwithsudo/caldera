cmake_minimum_required(VERSION 3.21)
project(caldera LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2)
find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)
if(NOT TARGET SQLite3::SQLite3)
    add_library(SQLite3::SQLite3 ALIAS SQLite::SQLite3)
endif()
if(WIN32 AND NOT PKG_CONFIG_EXECUTABLE)
    find_program(PKG_CONFIG_EXECUTABLE NAMES pkg-config pkgconf)
endif()
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

set(CALDERA_QML
    frontend/qml/Main.qml
    frontend/qml/Config.qml
    frontend/qml/dev/DevGrid.qml
    frontend/qml/pages/library/HomeScreen.qml
    frontend/qml/pages/library/LibraryStage.qml
    frontend/qml/pages/library/LibraryCard.qml
    frontend/qml/pages/library/BrowseView.qml
    frontend/qml/pages/library/GameListCard.qml
    frontend/qml/pages/library/LogoCard.qml
    frontend/qml/pages/library/RadialCard.qml
    frontend/qml/pages/library/GameConfigCard.qml
    frontend/qml/pages/library/AddGameCard.qml
    frontend/qml/pages/library/OptionsCard.qml
    frontend/qml/pages/library/SettingsCard.qml
    frontend/qml/components/BackgroundImage.qml
    frontend/qml/components/LibraryRow.qml
    frontend/qml/components/VerticalGameList.qml
    frontend/qml/components/StatusBlock.qml
    frontend/qml/components/primitives/list/List.qml
    frontend/qml/components/primitives/list/PathList.qml
    frontend/qml/components/primitives/list/TextList.qml
    frontend/qml/components/primitives/list/DropList.qml
    frontend/qml/components/primitives/list/SettingsList.qml
    frontend/qml/components/primitives/list/EntryList.qml
    frontend/qml/components/primitives/list/ToggleList.qml
    frontend/qml/components/primitives/list/SliderList.qml
    frontend/qml/modal/SearchGame.qml
    frontend/qml/modal/SetupGame.qml
    frontend/qml/keymaps/DualSenseKeymap.qml
    frontend/qml/keymaps/PromptGlyphs.qml
    frontend/qml/keymaps/t9keypad/T9Input.qml
    frontend/qml/keymaps/t9keypad/T9Pad.qml
    frontend/qml/keymaps/t9keypad/T9Keypad.qml
    frontend/qml/keymaps/t9keypad/T9KeypadBelow.qml
    frontend/qml/keymaps/t9keypad/T9KeyPrime.qml
)

foreach(qml ${CALDERA_QML})
    cmake_path(GET qml FILENAME qml_name)
    set_source_files_properties("${qml}" PROPERTIES
        QT_RESOURCE_ALIAS "${qml_name}"
    )
endforeach()
set_source_files_properties(frontend/qml/Config.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS Config.qml
)
set_source_files_properties(frontend/qml/keymaps/PromptGlyphs.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS PromptGlyphs.qml
)

set_source_files_properties(frontend/settings.json PROPERTIES
    QT_RESOURCE_ALIAS settings.json
)
set_source_files_properties(assets/fonts/GeistMono-Regular.ttf PROPERTIES
    QT_RESOURCE_ALIAS fonts/GeistMono-Regular.ttf
)
set_source_files_properties(assets/fonts/GeistMono-Bold.ttf PROPERTIES
    QT_RESOURCE_ALIAS fonts/GeistMono-Bold.ttf
)
set_source_files_properties(assets/fonts/promptfont.ttf PROPERTIES
    QT_RESOURCE_ALIAS fonts/promptfont.ttf
)
set_source_files_properties(assets/images/ar3nuh.png PROPERTIES
    QT_RESOURCE_ALIAS images/ar3nuh.png
)
set_source_files_properties(assets/images/cross.png PROPERTIES
    QT_RESOURCE_ALIAS images/cross.png
)
if(WIN32)
    set(CALDERA_LAUNCH_SOURCE backend/sources/launch_win.c)
else()
    set(CALDERA_LAUNCH_SOURCE backend/sources/launch.c)
endif()

qt_add_executable(caldera
    frontend/main.cpp
    frontend/bindings/GridModel.cpp
    inputcontrols/InputControls.cpp
    inputcontrols/PadKind.cpp
    frontend/bindings/LibraryModel.cpp
    frontend/bindings/GameSearch.cpp
    frontend/bindings/ProtonVersions.cpp
    frontend/bindings/AppSettings.cpp
    frontend/bindings/logo_light.cpp
    backend/grid.c
    backend/sources/steam/steam_read.c
    backend/sources/igdb/igdb_read.c
    backend/sources/manual_add.c
    ${CALDERA_LAUNCH_SOURCE}
)
if(WIN32)
    target_sources(caldera PRIVATE backend/win_posix.c)
endif()

if(NOT CALDERA_VERSION)
    set(CALDERA_VERSION "0.0.1")
endif()

target_include_directories(caldera PRIVATE backend frontend/bindings inputcontrols)
target_compile_definitions(caldera PRIVATE
    CALDERA_QML_SOURCE_DIR="${CMAKE_SOURCE_DIR}/frontend/qml"
    CALDERA_SETTINGS_DEFAULT="${CMAKE_SOURCE_DIR}/frontend/settings.json"
    CALDERA_VERSION="${CALDERA_VERSION}"
)

qt_add_qml_module(caldera
    URI Caldera
    VERSION 1.0
    QML_FILES ${CALDERA_QML}
)

qt_add_resources(caldera fonts
    PREFIX "/"
    FILES
        frontend/settings.json
        assets/fonts/GeistMono-Regular.ttf
        assets/fonts/GeistMono-Bold.ttf
        assets/fonts/promptfont.ttf
        assets/images/ar3nuh.png
        assets/images/cross.png
)

target_link_libraries(caldera PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::QuickDialogs2 SQLite3::SQLite3 Threads::Threads PkgConfig::SDL2)

include(GNUInstallDirs)
install(TARGETS caldera RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/caldera.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

add_executable(grid_test
    backend/grid.c
    tests/grid_test.c
)
target_include_directories(grid_test PRIVATE backend)
