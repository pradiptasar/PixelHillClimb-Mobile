QT += core gui widgets
CONFIG += c++17 warn_on
QMAKE_CXXFLAGS += -Wall -Wextra
TARGET = PixelHillClimb
TEMPLATE = app

SOURCES += main.cpp gamewidget.cpp physics.cpp
HEADERS += gamewidget.h physics.h

android {
    ANDROID_PACKAGE_SOURCE_DIR = $$PWD/android
    ANDROID_ABIS = arm64-v8a armeabi-v7a
    DISTFILES += android/AndroidManifest.xml
}

ios {
    QMAKE_INFO_PLIST = ios/Info.plist
    DISTFILES += ios/Info.plist
}
