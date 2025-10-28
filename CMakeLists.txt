cmake_minimum_required(VERSION 3.16)

project(BOX_check_Qt_server LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ✅ Network 모듈 추가 (Qt6 또는 Qt5 자동 인식)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Network)

add_executable(BOX_check_Qt_server
    main.cpp
)

set_target_properties(BOX_check_Qt_server PROPERTIES WIN32_EXECUTABLE OFF)

# ✅ Network 모듈도 함께 링크
target_link_libraries(BOX_check_Qt_server
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network
)

include(GNUInstallDirs)
install(TARGETS BOX_check_Qt_server
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
