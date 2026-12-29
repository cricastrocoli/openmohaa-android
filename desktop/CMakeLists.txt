# The Steam Deck (Linux) launcher: openmohaa-launcher, in C with SDL3 (downloaded and linked
# statically). It looks like the Android app's launcher and starts the game (the OpenMoHAA
# engine, built separately from src/openmohaa: see build_linux.sh).
cmake_minimum_required(VERSION 3.24)
project(openmohaa_launcher C)

set(MOHAA_VERSION "2.6.0" CACHE STRING "The launcher's version, shown in its footer")
set(CMAKE_C_STANDARD 11)

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/releases/download/release-3.2.24/SDL3-3.2.24.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(SDL3)

# Fonts and pictures built in as C arrays.
set(UI_ASSETS
  "ui_font_regular|kUiFontRegular|third_party/fonts/NotoSans-Regular.ttf"
  "ui_font_bold|kUiFontBold|third_party/fonts/NotoSans-Bold.ttf"
  "ui_font_symbols|kUiFontSymbols|third_party/fonts/NotoSansSymbols-subset.ttf"
  "ui_font_symbols2|kUiFontSymbols2|third_party/fonts/NotoSansSymbols2-subset.ttf"
  "ui_font_math|kUiFontMath|third_party/fonts/NotoSansMath-subset.ttf"
  "ui_font_arrows|kUiFontArrows|third_party/fonts/DejaVuSans-subset.ttf"
  "ui_logo|kUiLogo|assets/medal.png"
  "ui_cricas|kUiCricas|assets/cricas.png"
  "ui_github|kUiGithub|assets/github.png"
)
set(UI_HEADERS "")
foreach(entry ${UI_ASSETS})
  string(REPLACE "|" ";" parts "${entry}")
  list(GET parts 0 header)
  list(GET parts 1 symbol)
  list(GET parts 2 file)
  add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/gen/${header}.h
    COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_SOURCE_DIR}/${file} -DOUT=${CMAKE_BINARY_DIR}/gen/${header}.h
      -DNAME=${symbol} -P ${CMAKE_SOURCE_DIR}/cmake/bin2h.cmake
    DEPENDS ${CMAKE_SOURCE_DIR}/${file} ${CMAKE_SOURCE_DIR}/cmake/bin2h.cmake)
  list(APPEND UI_HEADERS ${CMAKE_BINARY_DIR}/gen/${header}.h)
endforeach()

add_executable(openmohaa-launcher
  src/launcher.c src/gamedata.c src/steam_shortcut.c src/ui.c third_party/miniz/miniz.c ${UI_HEADERS})
target_include_directories(openmohaa-launcher PRIVATE src ${CMAKE_BINARY_DIR}/gen)
target_compile_definitions(openmohaa-launcher PRIVATE MOHAA_VERSION="${MOHAA_VERSION}")
target_link_libraries(openmohaa-launcher PRIVATE SDL3::SDL3 m)
