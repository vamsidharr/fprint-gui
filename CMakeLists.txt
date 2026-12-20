cmake_minimum_required(VERSION 3.16)
project(fprint-gui VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets DBus)

add_executable(fprint-gui
  src/main.cpp
  src/MainWindow.cpp src/MainWindow.h
  src/HandPicker.cpp src/HandPicker.h
  src/FprintdDevice.cpp src/FprintdDevice.h
  resources.qrc
)
target_compile_definitions(fprint-gui PRIVATE
  FINGERPRINT_GUI_VERSION="${PROJECT_VERSION}"
)
target_compile_options(fprint-gui PRIVATE -Wall -Wextra)
target_link_libraries(fprint-gui PRIVATE Qt6::Widgets Qt6::DBus)

install(TARGETS fprint-gui RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES fprint-gui.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
foreach(size 16 24 32 48 96)
  install(FILES res/hicolor/${size}x${size}/apps/fprint-gui.png
          DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps)
endforeach()
