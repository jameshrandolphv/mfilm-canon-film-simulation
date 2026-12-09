# M-Film Print Kiosk: the camera's darkroom on a Mac or a Windows PC (README.md)
#
#   cmake -S ml-dev/kiosk -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
#
# Two programs: mfilm-kiosk (the window; raylib, fetched at configure time) and mfilm-kiosk-cli
# (the same without a window). -DKIOSK_GUI=OFF builds the command line one alone, with nothing
# fetched. Windows: MinGW-w64 (MSYS2), as .github/workflows/kiosk.yml does.
cmake_minimum_required(VERSION 3.16)
project(mfilm_kiosk C)

option(KIOSK_GUI "Build the window (needs raylib, fetched from GitHub)" ON)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(FILMOS ${CMAKE_CURRENT_SOURCE_DIR}/../filmos)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/../../VERSION MFILM_VERSION)
string(STRIP "${MFILM_VERSION}" MFILM_VERSION)
# the commit too, so a screenshot says which build it is ("0.2.4 (71e11d3)")
# (CI passes the branch's commit: a pull request's run builds a merge commit of its own)
find_package(Git QUIET)
if(GIT_FOUND AND NOT KIOSK_COMMIT)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE KIOSK_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
set(KIOSK_VERSION "${MFILM_VERSION}")
if(KIOSK_COMMIT)
    set(KIOSK_VERSION "${MFILM_VERSION} (${KIOSK_COMMIT})")
endif()

find_package(Threads REQUIRED)

# the camera's darkroom, as the camera builds it (no FOS_DEV_TEST): it reads the card's film
# tables and spreads its grain through the camera's plates, so a print is the camera's own
add_library(darkroom STATIC
    ${FILMOS}/fos_dev.c ${FILMOS}/fos_lab.c ${FILMOS}/fos_print.c ${FILMOS}/fos_looks.c
    ${FILMOS}/fos_film.c ${FILMOS}/fos_gfx.c ${FILMOS}/fos_jpeg.c)
target_include_directories(darkroom PUBLIC ${FILMOS})
# FOS_DNG: the darkroom reads DNGs too (a Leica's): the camera's build doesn't
target_compile_definitions(darkroom PRIVATE MFILM_VERSION="${MFILM_VERSION}" FOS_DNG)
# the camera's JPEG encoder under names of its own: kc_out.c takes fos_jpeg_* and hands a JPEG on
set_source_files_properties(${FILMOS}/fos_jpeg.c PROPERTIES COMPILE_DEFINITIONS
    "fos_jpeg_begin=fosj_begin;fos_jpeg_rows=fosj_rows;fos_jpeg_end=fosj_end;fos_jpeg_write=fosj_write")

set(KIOSK_CORE_SRC kc_core.c kc_photos.c kc_port.c kc_out.c kc_sys.c)
if(APPLE)
    # macOS's own folder chooser, in the kiosk's process: a card chosen there, the kiosk may read
    enable_language(OBJC)
    list(APPEND KIOSK_CORE_SRC kc_mac.m)
endif()
add_library(kiosk_core STATIC ${KIOSK_CORE_SRC})
target_include_directories(kiosk_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${FILMOS})
target_compile_definitions(kiosk_core PRIVATE MFILM_VERSION="${KIOSK_VERSION}")
target_link_libraries(kiosk_core PUBLIC darkroom Threads::Threads)
if(APPLE)
    target_link_libraries(kiosk_core PUBLIC m "-framework Cocoa")
elseif(WIN32)
    target_link_libraries(kiosk_core PUBLIC shell32 ole32)
else()
    target_link_libraries(kiosk_core PUBLIC m)
endif()

add_executable(mfilm-kiosk-cli cli.c)
target_link_libraries(mfilm-kiosk-cli PRIVATE kiosk_core)
if(MINGW)
    target_link_options(mfilm-kiosk-cli PRIVATE -static)
endif()

if(KIOSK_GUI)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    set(CUSTOMIZE_BUILD ON CACHE BOOL "" FORCE)
    set(SUPPORT_MODULE_RAUDIO OFF CACHE BOOL "" FORCE)
    set(SUPPORT_MODULE_RMODELS OFF CACHE BOOL "" FORCE)
    # raylib 5.5, by its commit: the tag's, so a moved tag can't change what is built
    FetchContent_Declare(raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG c1ab645ca298a2801097931d1079b10ff7eb9df8)
    FetchContent_MakeAvailable(raylib)

    # the film OS's typefaces, built in: one generated source each
    set(FONTS_C "")
    foreach(pair "kc_font_semibold=Barlow-SemiBold.ttf" "kc_font_condensed=BarlowCondensed-Bold.ttf")
        string(REPLACE "=" ";" pair "${pair}")
        list(GET pair 0 name)
        list(GET pair 1 ttf)
        set(src ${CMAKE_CURRENT_BINARY_DIR}/${name}.c)
        add_custom_command(OUTPUT ${src}
            COMMAND ${CMAKE_COMMAND} -DOUT=${src} -DNAME=${name} -DFILE=${FILMOS}/fonts/${ttf}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/embed.cmake
            DEPENDS ${FILMOS}/fonts/${ttf} embed.cmake)
        list(APPEND FONTS_C ${src})
    endforeach()

    # the app's icon: the film roll from the Choose Rolls button (tools/icon.py makes icon/)
    if(APPLE)
        set(MACOSX_BUNDLE_BUNDLE_NAME "M-Film Print Kiosk")
        set(MACOSX_BUNDLE_GUI_IDENTIFIER "com.hngseries.mfilm.kiosk")
        set(MACOSX_BUNDLE_SHORT_VERSION_STRING "${MFILM_VERSION}")
        set(MACOSX_BUNDLE_BUNDLE_VERSION "${MFILM_VERSION}")
        set(MACOSX_BUNDLE_ICON_FILE mfilm.icns)
        set(ICON_MAC ${CMAKE_CURRENT_SOURCE_DIR}/icon/mfilm.icns)
        set_source_files_properties(${ICON_MAC} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        add_executable(mfilm-kiosk MACOSX_BUNDLE gui.c ${FONTS_C} ${ICON_MAC})
        set_target_properties(mfilm-kiosk PROPERTIES OUTPUT_NAME "M-Film Print Kiosk"
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in)
    elseif(WIN32)
        enable_language(RC)
        set(KIOSK_ICO ${CMAKE_CURRENT_SOURCE_DIR}/icon/mfilm.ico)
        configure_file(kiosk.rc.in ${CMAKE_CURRENT_BINARY_DIR}/kiosk.rc @ONLY)
        add_executable(mfilm-kiosk WIN32 gui.c ${FONTS_C} ${CMAKE_CURRENT_BINARY_DIR}/kiosk.rc)
        target_link_options(mfilm-kiosk PRIVATE -static)
    else()
        add_executable(mfilm-kiosk gui.c ${FONTS_C})
    endif()
    target_link_libraries(mfilm-kiosk PRIVATE kiosk_core raylib)
endif()
