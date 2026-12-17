cmake_minimum_required(VERSION 3.21)
project(DaDrop VERSION 0.4 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# ON hides the black console window (used by package.ps1 for the release build).
option(DADROP_NO_CONSOLE "Hide the console window" OFF)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Sql PrintSupport Multimedia MultimediaWidgets)

qt_add_executable(DaDrop
    src/main.cpp
    src/mainwindow.h
    src/mainwindow.cpp
    src/server/httpserver.h
    src/server/httpserver.cpp
    src/server/webpage.h
    src/util/netutil.h
    src/util/netutil.cpp
    src/util/mdnsresponder.h
    src/util/mdnsresponder.cpp
    src/util/fileicons.h
    src/util/fileicons.cpp
    src/util/qrutil.h
    src/util/qrutil.cpp
    src/util/qrcodegen.hpp
    src/util/qrcodegen.cpp
    resources.qrc
)

target_include_directories(DaDrop PRIVATE src src/util)
target_link_libraries(DaDrop PRIVATE Qt6::Widgets Qt6::Network Qt6::Sql Qt6::PrintSupport Qt6::Multimedia Qt6::MultimediaWidgets)

if(WIN32 AND DADROP_NO_CONSOLE)
    set_target_properties(DaDrop PROPERTIES WIN32_EXECUTABLE ON)
endif()

if(WIN32)
    find_program(WINDEPLOYQT windeployqt HINTS "${CMAKE_PREFIX_PATH}/bin")
    if(WINDEPLOYQT)
        add_custom_command(TARGET DaDrop POST_BUILD
            COMMAND ${WINDEPLOYQT} --no-translations $<TARGET_FILE:DaDrop>)
    endif()
endif()
