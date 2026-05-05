cmake_minimum_required(VERSION 3.5)

project(SubArrayTool VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets SerialPort Network)

add_executable(SubArrayTool
    main.cpp
    mainwindow.cpp
    mywidget.cpp
    serialworker.cpp
    serialworkerimpl.cpp
    logindialog.cpp
    mainwindow.ui
    mywidget.ui
)

target_link_libraries(SubArrayTool
    PRIVATE
        Qt5::Widgets
        Qt5::SerialPort
        Qt5::Network
)

if (WIN32)
    set_target_properties(SubArrayTool PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

