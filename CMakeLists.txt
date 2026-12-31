# Configure with [fxsdk build-cg], which provides the toolchain file and
# module path of the fxSDK for the Casio fx-CG50.
cmake_minimum_required(VERSION 3.15)
project(CHMSOLV C)

include(GenerateG3A)
find_package(Gint 2.9 REQUIRED)

set(SOURCES
    src/main.c
    src/utf8.c
    src/arabic.c
    src/render.c
    src/numfmt.c
    src/units.c
    src/formulas.c
    src/calc_launcher.c
)

add_executable(chmsolv ${SOURCES})

target_include_directories(chmsolv PRIVATE src)
target_compile_options(chmsolv PRIVATE -std=c11 -Wall -Wextra -Os -Wstack-usage=512 -Werror -fstack-usage)
target_link_libraries(chmsolv Gint::Gint m)

if("${FXSDK_PLATFORM_LONG}" STREQUAL "fxCG50")
    generate_g3a(
        TARGET chmsolv
        OUTPUT "CHMSOLV.g3a"
        NAME "CHMSOLV"
        ICONS assets-cg/icon-uns.png assets-cg/icon-sel.png
    )
else()
    message(FATAL_ERROR "This project targets fx-CG50. Build with: fxsdk build-cg")
endif()
