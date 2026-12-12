cmake_minimum_required(VERSION 3.21)
project(caldera LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickDialogs2)
find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

set_source_files_properties(frontend/Main.qml PROPERTIES
    QT_RESOURCE_ALIAS Main.qml
)
set_source_files_properties(frontend/config.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_QML_SOURCE_TYPENAME Config
    QT_RESOURCE_ALIAS Config.qml
)
set_source_files_properties(frontend/Home/HomeLibrary.qml PROPERTIES
    QT_RESOURCE_ALIAS HomeLibrary.qml
)
set_source_files_properties(frontend/Home/BackgroundImage.qml PROPERTIES
    QT_RESOURCE_ALIAS BackgroundImage.qml
)
set_source_files_properties(frontend/Home/LibraryPageContainer.qml PROPERTIES
    QT_RESOURCE_ALIAS LibraryPageContainer.qml
)
set_source_files_properties(frontend/Home/HomePrimitives/LibraryRow.qml PROPERTIES
    QT_RESOURCE_ALIAS LibraryRow.qml
)
set_source_files_properties(frontend/Home/HomeScreen.qml PROPERTIES
    QT_RESOURCE_ALIAS HomeScreen.qml
)
set_source_files_properties(frontend/Home/HomePrimitives/VerticalGameList.qml PROPERTIES
    QT_RESOURCE_ALIAS VerticalGameList.qml
)
set_source_files_properties(frontend/Home/game_settings.qml PROPERTIES
    QT_QML_SOURCE_TYPENAME GameSettings
    QT_RESOURCE_ALIAS GameSettings.qml
)
set_source_files_properties(frontend/Home/search_game.qml PROPERTIES
    QT_QML_SOURCE_TYPENAME SearchGame
    QT_RESOURCE_ALIAS SearchGame.qml
)
set_source_files_properties(frontend/Home/setup_game.qml PROPERTIES
    QT_QML_SOURCE_TYPENAME SetupGame
    QT_RESOURCE_ALIAS SetupGame.qml
)
set_source_files_properties(frontend/Home/statusblock.qml PROPERTIES
    QT_QML_SOURCE_TYPENAME StatusBlock
    QT_RESOURCE_ALIAS StatusBlock.qml
)
set_source_files_properties(frontend/DevGrid.qml PROPERTIES
    QT_RESOURCE_ALIAS DevGrid.qml
)
set_source_files_properties(frontend/fonts/GeistMono-Regular.ttf PROPERTIES
    QT_RESOURCE_ALIAS fonts/GeistMono-Regular.ttf
)
set_source_files_properties(frontend/fonts/GeistMono-Bold.ttf PROPERTIES
    QT_RESOURCE_ALIAS fonts/GeistMono-Bold.ttf
)
set_source_files_properties(frontend/images/ar3nuh.png PROPERTIES
    QT_RESOURCE_ALIAS images/ar3nuh.png
)
set_source_files_properties(frontend/images/cross.png PROPERTIES
    QT_RESOURCE_ALIAS images/cross.png
)
set_source_files_properties(frontend/Keymaps/DualSense_keymap.qml PROPERTIES
    QT_QML_SOURCE_TYPENAME DualSenseKeymap
    QT_RESOURCE_ALIAS DualSenseKeymap.qml
)
file(GLOB CALDERA_P5_ALT2 CONFIGURE_DEPENDS "frontend/images/Keys/P5Gamepad/Alt 2/*.png")
foreach(icon ${CALDERA_P5_ALT2})
    cmake_path(GET icon FILENAME icon_name)
    set_source_files_properties("${icon}" PROPERTIES
        QT_RESOURCE_ALIAS "images/keys/p5/${icon_name}"
    )
endforeach()


qt_add_executable(caldera
    frontend/main.cpp
    frontend/grid_model.cpp
    frontend/gamepad.cpp
    frontend/library_model.cpp
    frontend/game_search.cpp
    frontend/proton_versions.cpp
    frontend/logo_light.cpp
    backend/grid.c
    backend/sources/steam_read.c
    backend/sources/IGDB_read.c
    backend/sources/manual_add.c
    backend/sources/launch.c
    backend/keyhandlers/DualSense_keyhandler.c
)

target_include_directories(caldera PRIVATE backend frontend)

qt_add_qml_module(caldera
    URI Caldera
    VERSION 1.0
    QML_FILES
        frontend/Main.qml
        frontend/config.qml
        frontend/DevGrid.qml
        frontend/Home/HomeLibrary.qml
        frontend/Home/BackgroundImage.qml
        frontend/Home/LibraryPageContainer.qml
        frontend/Home/HomePrimitives/LibraryRow.qml
        frontend/Home/HomeScreen.qml
        frontend/Home/HomePrimitives/VerticalGameList.qml
        frontend/Home/game_settings.qml
        frontend/Home/search_game.qml
        frontend/Home/setup_game.qml
        frontend/Home/statusblock.qml
        frontend/Keymaps/DualSense_keymap.qml
)

qt_add_resources(caldera fonts
    PREFIX "/"
    FILES
        frontend/fonts/GeistMono-Regular.ttf
        frontend/fonts/GeistMono-Bold.ttf
        frontend/images/ar3nuh.png
        frontend/images/cross.png
        ${CALDERA_P5_ALT2}
)

target_link_libraries(caldera PRIVATE Qt6::Quick Qt6::QuickDialogs2 SQLite3::SQLite3 Threads::Threads)

add_executable(grid_test
    backend/grid.c
    backend/grid_test.c
)
target_include_directories(grid_test PRIVATE backend)
