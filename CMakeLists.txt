cmake_minimum_required(VERSION 3.15)
project(MonitorJakosciPowietrza VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_GUI    "Buduj wersję Qt GUI"         ON)
option(BUILD_CLI    "Buduj wersję konsolową"       ON)
option(BUILD_TESTS  "Buduj testy jednostkowe"      ON)
option(BUILD_DOCS   "Generuj dokumentację Doxygen" OFF)

# ── nlohmann/json ──────────────────────────────────────────────────────────
include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# ── libcurl ────────────────────────────────────────────────────────────────
find_package(CURL REQUIRED)

# ── Qt5 / Qt6 ─────────────────────────────────────────────────────────────
if(BUILD_GUI)
    find_package(Qt6 QUIET COMPONENTS Core Widgets)
    if(Qt6_FOUND)
        set(QT_LIBS Qt6::Core Qt6::Widgets)
        message(STATUS "  [OK] Qt6 znaleziony")
    else()
        find_package(Qt5 QUIET COMPONENTS Core Widgets)
        if(Qt5_FOUND)
            set(QT_LIBS Qt5::Core Qt5::Widgets)
            message(STATUS "  [OK] Qt5 znaleziony")
        else()
            message(WARNING
                "  [BRAK Qt] GUI nie zostanie zbudowane.\n"
                "  Linux:   sudo apt install qtbase5-dev qt5-default\n"
                "  macOS:   brew install qt5  &&  export PATH=$(brew --prefix qt5)/bin:$PATH\n"
                "  Windows: zainstaluj Qt z https://www.qt.io/download")
            set(BUILD_GUI OFF)
        endif()
    endif()
endif()

if(BUILD_GUI AND (Qt5_FOUND OR Qt6_FOUND))
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTORCC ON)
endif()

# ── Biblioteka współdzielona ───────────────────────────────────────────────
add_library(monitor_lib STATIC
    src/api/GiosApiClient.cpp
    src/database/JsonDatabase.cpp
    src/analysis/DataAnalyzer.cpp
    src/chart/ConsoleChart.cpp
    src/ui/ConsoleUI.cpp
)
target_include_directories(monitor_lib PUBLIC src)
target_link_libraries(monitor_lib PUBLIC CURL::libcurl nlohmann_json::nlohmann_json)
if(WIN32)
    target_link_libraries(monitor_lib PUBLIC ws2_32 wldap32 crypt32)
endif()

# ── Wersja GUI ─────────────────────────────────────────────────────────────
if(BUILD_GUI)
    if(WIN32)
        add_executable(monitor_gui WIN32
            src/main_gui.cpp src/gui/MainWindow.cpp src/gui/ChartWidget.cpp)
    else()
        add_executable(monitor_gui
            src/main_gui.cpp src/gui/MainWindow.cpp src/gui/ChartWidget.cpp)
    endif()
    target_include_directories(monitor_gui PRIVATE src)
    target_link_libraries(monitor_gui PRIVATE monitor_lib ${QT_LIBS})
endif()

# ── Wersja konsolowa ───────────────────────────────────────────────────────
if(BUILD_CLI)
    add_executable(monitor src/main.cpp)
    target_link_libraries(monitor PRIVATE monitor_lib)
endif()

# ── Testy jednostkowe ──────────────────────────────────────────────────────
if(BUILD_TESTS)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.14.0
        GIT_SHALLOW    TRUE
    )
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    enable_testing()

    add_executable(monitor_testy
        tests/test_DataAnalyzer.cpp
        tests/test_JsonDatabase.cpp
        tests/test_Models.cpp
    )
    target_include_directories(monitor_testy PRIVATE src)
    target_link_libraries(monitor_testy PRIVATE monitor_lib GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(monitor_testy)
endif()

# ── Dokumentacja Doxygen ───────────────────────────────────────────────────
if(BUILD_DOCS)
    find_package(Doxygen)
    if(DOXYGEN_FOUND)
        add_custom_target(docs
            COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_SOURCE_DIR}/Doxyfile
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            COMMENT "Generowanie dokumentacji Doxygen...")
    endif()
endif()

# ── Podsumowanie ───────────────────────────────────────────────────────────
message(STATUS "")
message(STATUS "  Monitor Jakości Powietrza v2.0 – cmake OK")
message(STATUS "  Budowanie  : cmake --build .")
if(BUILD_GUI)
    message(STATUS "  GUI        : ./monitor_gui  (lub monitor_gui.exe)")
endif()
if(BUILD_CLI)
    message(STATUS "  Konsolowy  : ./monitor")
endif()
if(BUILD_TESTS)
    message(STATUS "  Testy      : ctest --output-on-failure")
endif()
message(STATUS "")
