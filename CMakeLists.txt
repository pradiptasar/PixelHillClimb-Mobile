cmake_minimum_required(VERSION 3.19)
project(PixelHillClimb VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Gui Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Widgets)

set(PROJECT_SOURCES
    main.cpp
    gamewidget.cpp
    gamewidget.h
    physics.cpp
    physics.h
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(PixelHillClimb
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
else()
    if(ANDROID)
        add_library(PixelHillClimb SHARED ${PROJECT_SOURCES})
    else()
        add_executable(PixelHillClimb ${PROJECT_SOURCES})
    endif()
endif()

target_link_libraries(PixelHillClimb PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
)

if(ANDROID)
    set_target_properties(PixelHillClimb PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    )
endif()

if(IOS)
    set_target_properties(PixelHillClimb PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist"
    )
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(PixelHillClimb)
endif()
