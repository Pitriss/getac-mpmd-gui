cmake_minimum_required(VERSION 3.16)

project(getac-mpmd-gui
    VERSION 0.1.0
    DESCRIPTION "Desktop frontends for the Getac MPMD rotation daemon"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TDE_FRONTEND "Build the native TDE frontend" OFF)
option(BUILD_QT6_FRONTEND "Build the Qt 6 frontend" OFF)
option(BUILD_TESTING "Build shared-core tests" ON)

add_library(mpmd-gui-core STATIC
    core/src/daemon_client.cpp
)

target_include_directories(mpmd-gui-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core/include>
)

if(BUILD_TESTING)
    include(CTest)
    find_package(Threads REQUIRED)
    add_executable(daemon-client-test tests/daemon_client_test.cpp)
    target_link_libraries(daemon-client-test PRIVATE mpmd-gui-core Threads::Threads)
    add_test(NAME daemon-client-test COMMAND daemon-client-test)
endif()

if(BUILD_TDE_FRONTEND)
    message(FATAL_ERROR "TDE frontend has not been implemented yet")
endif()

if(BUILD_QT6_FRONTEND)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)

    add_executable(getac-mpmd-qt6
        frontends/qt6/main.cpp
    )
    target_link_libraries(getac-mpmd-qt6
        PRIVATE mpmd-gui-core Qt6::Widgets
    )
endif()
