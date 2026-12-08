cmake_minimum_required(VERSION 3.21)
project(caldera LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick)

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
set_source_files_properties(frontend/Home/HomePrimitives/LibraryRow.qml PROPERTIES
    QT_RESOURCE_ALIAS LibraryRow.qml
)
set_source_files_properties(frontend/DevGrid.qml PROPERTIES
    QT_RESOURCE_ALIAS DevGrid.qml
)

qt_add_executable(caldera
    frontend/main.cpp
    frontend/grid_model.cpp
    frontend/gamepad.cpp
    backend/grid.c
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
        frontend/Home/HomePrimitives/LibraryRow.qml
)

target_link_libraries(caldera PRIVATE Qt6::Quick)

add_executable(grid_test
    backend/grid.c
    backend/grid_test.c
)
target_include_directories(grid_test PRIVATE backend)
