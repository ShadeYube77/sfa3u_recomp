cmake_minimum_required(VERSION 3.24)
project(sfa3u_recomp C CXX)
set(CMAKE_C_STANDARD 11)

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON  CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz)
FetchContent_MakeAvailable(SDL3)

file(GLOB GEN_SOURCES ${CMAKE_SOURCE_DIR}/gen/*.c)
set_source_files_properties(${GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

set(SFA3U_RES "")
if(WIN32 AND EXISTS ${CMAKE_SOURCE_DIR}/src/sfa3u.ico)   # optional: put your own icon at src/sfa3u.ico
  set(SFA3U_RES src/sfa3u.rc)
endif()
add_executable(sfa3u WIN32 ${SFA3U_RES} src/main.c src/osdwin.c src/game.c src/boot_state.c src/kernel.c src/hle.c src/video.c src/qsound.c src/disc.c src/adx.c src/audio.c src/overlay.c src/spu.c src/z80.c src/sndcpu.c ${GEN_SOURCES})
target_include_directories(sfa3u PRIVATE src gen)
target_link_libraries(sfa3u PRIVATE SDL3::SDL3-static)
if(WIN32)
  target_link_libraries(sfa3u PRIVATE user32 gdi32)
endif()
if(WIN32)
  target_link_options(sfa3u PRIVATE /STACK:16777216)
endif()
