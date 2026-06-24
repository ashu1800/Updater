cmake_minimum_required(VERSION 3.20)
project(LightweightUpdater LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(updater_core
    src/args.cpp
    src/download_metadata.cpp
    src/download_plan.cpp
    src/hash.cpp
    src/log.cpp
    src/ui.cpp
    src/ui_format.cpp
    src/ui_layout.cpp
)

target_include_directories(updater_core PUBLIC src)
target_compile_definitions(updater_core PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(updater_core PRIVATE bcrypt user32 gdi32 gdiplus)

add_executable(updater WIN32
    src/download.cpp
    src/elevation.cpp
    src/file_ops.cpp
    src/main.cpp
)

target_link_libraries(updater PRIVATE updater_core winhttp shell32)
target_compile_definitions(updater PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

add_executable(updater_tests
    tests/test_args.cpp
    tests/test_download_metadata.cpp
    tests/test_download_plan.cpp
    tests/test_hash.cpp
    tests/test_ui_layout.cpp
    tests/test_ui_format.cpp
    tests/test_ui.cpp
    tests/test_main.cpp
)

target_link_libraries(updater_tests PRIVATE updater_core)
target_compile_definitions(updater_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

if (MSVC)
    set(CMAKE_CXX_USE_RESPONSE_FILE_FOR_INCLUDES OFF)
    target_compile_options(updater_core PRIVATE /utf-8)
    target_compile_options(updater_tests PRIVATE /utf-8)
    target_compile_options(updater PRIVATE /utf-8)
    target_compile_options(updater PRIVATE /O1 /Gy /Gw)
    target_link_options(updater PRIVATE /OPT:REF /OPT:ICF)
endif()

if (MINGW)
    target_link_options(updater PRIVATE -municode)
endif()

enable_testing()
add_test(NAME updater_tests COMMAND updater_tests)
