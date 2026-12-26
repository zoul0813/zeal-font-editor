cmake_minimum_required(VERSION 3.19)
set(ZOS_TOOLCHAIN sdcc)
include($ENV{ZOS_PATH}/cmake/zos_init.cmake)
project(zfe C)
find_program(CMAKE_OBJCOPY NAMES objcopy REQUIRED)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
zos_use(zvb)
find_package(ZVB_SDK REQUIRED)
add_executable(zfe src/main.c src/video.c src/format.c src/window.c src/document.c src/save.c src/editor.c)
target_include_directories(zfe PRIVATE $ENV{ZVB_SDK_PATH}/include)
target_compile_options(zfe PRIVATE --opt-code-size)
target_link_libraries(zfe PRIVATE zvb_gfx)
add_subdirectory(zui)
add_dependencies(zfe zeal_ui zeal_ui_suite)
target_include_directories(zfe PRIVATE zui/include)
target_link_libraries(zfe PRIVATE "-k ${CMAKE_CURRENT_BINARY_DIR}/zui" "-l zeal_ui.lib" "-l zeal_ui_suite.lib")
set_property(TARGET zfe APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_BINARY_DIR}/zui/zeal_ui.lib"
    "${CMAKE_CURRENT_BINARY_DIR}/zui/zeal_ui_suite.lib")
zos_add_outputs(zfe)

# Native diagnostic; never include this program in the user package.
add_executable(fonttest tests/document_native.c src/document.c src/window.c src/format.c)
target_include_directories(fonttest PRIVATE src)
target_compile_options(fonttest PRIVATE --opt-code-size)
zos_add_outputs(fonttest)

add_executable(filetest tests/file_native.c src/document.c src/window.c src/format.c src/save.c src/video.c)
target_include_directories(filetest PRIVATE src $ENV{ZVB_SDK_PATH}/include)
target_compile_options(filetest PRIVATE --opt-code-size)
target_link_libraries(filetest PRIVATE zvb_gfx)
zos_add_outputs(filetest)

add_dependencies(filetest zeal_ui zeal_ui_suite)
target_include_directories(filetest PRIVATE zui/include)
target_link_libraries(filetest PRIVATE "-k ${CMAKE_CURRENT_BINARY_DIR}/zui" "-l zeal_ui.lib" "-l zeal_ui_suite.lib")
set_property(TARGET filetest APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_BINARY_DIR}/zui/zeal_ui.lib"
    "${CMAKE_CURRENT_BINARY_DIR}/zui/zeal_ui_suite.lib")
