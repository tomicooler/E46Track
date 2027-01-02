cmake_minimum_required(VERSION 3.16)

project(App VERSION 2.0 LANGUAGES CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS
  Bluetooth
  Core
  Gui
  Quick
  QuickControls2
  Network
  Positioning
  Svg
  LinguistTools
)

if(ANDROID)
  find_package(Qt6 REQUIRED COMPONENTS Sensors)
else()
  find_package(Qt6 REQUIRED COMPONENTS SerialPort)
  find_package(Qt6 QUIET COMPONENTS Sensors)
endif()

add_library(e46track_core STATIC
  adapterframer.h
  androidstorage.cpp
  androidstorage.h
  bluetoothinterface.cpp
  bluetoothinterface.h
  canframe.h
  e46candecoder.h
  imuprocessor.h
  imusensor.cpp
  imusensor.h
  stncanprotocol.cpp
  stncanprotocol.h
  slipangle.h
  arcpedalitem.cpp
  arcpedalitem.h
  telemetrychartitem.cpp
  telemetrychartitem.h
  telemetryhistory.h
  tcpinterface.cpp
  tcpinterface.h
  ds2message.h
  model.h
  model.cpp
  extractors.h
  facade.cpp
  facade.h
  requester.h
  dashboarditem.cpp
  dashboarditem.h
  dashboardrenderer.cpp
  dashboardrenderer.h
  datalogger.cpp
  datalogger.h
  replaymodel.cpp
  replaymodel.h
  location.cpp
  location.h
  zipwriter.cpp
  zipwriter.h
)

target_include_directories(e46track_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(e46track_core PUBLIC
  Qt6::Bluetooth
  Qt6::Core
  Qt6::Gui
  Qt6::Quick
  Qt6::Network
  Qt6::QuickControls2
  Qt6::Svg
  Qt6::Positioning
)

if(Qt6Sensors_FOUND)
  target_link_libraries(e46track_core PUBLIC Qt6::Sensors)
  target_compile_definitions(e46track_core PUBLIC E46TRACK_HAS_SENSORS)
endif()

if(NOT ANDROID)
  target_sources(e46track_core PRIVATE
    serialinterface.h
    serialinterface.cpp
  )
  target_link_libraries(e46track_core PUBLIC Qt6::SerialPort)
endif()

set(TS_FILES App_en_US.ts)

qt_add_executable(App
  main.cpp
  qml.qrc
)

target_compile_definitions(App
  PRIVATE $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:QT_QML_DEBUG>
)

target_link_libraries(App PRIVATE e46track_core)

qt_add_lrelease(App TS_FILES ${TS_FILES})

if(ANDROID)
  set_target_properties(App PROPERTIES
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    QT_ANDROID_PACKAGE_NAME "com.tomicooler.bmw.e46track"
    QT_ANDROID_MIN_SDK_VERSION 28
    QT_ANDROID_TARGET_SDK_VERSION 36
    QT_ANDROID_VERSION_CODE 11
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_ABIS "arm64-v8a;armeabi-v7a"
  )
else()
  include(CTest)
  if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
  endif()
endif()
