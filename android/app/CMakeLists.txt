# libmain.so, which SDL's Java side loads: the launcher build of the
# Makefile (make tcc) for Android. The program translates the player's
# S2.EXE on the device and compiles it with TinyCC, so the APK holds no
# code of the game. version.h, fonts.c and icon.c come from make on the
# build machine (tools/android.sh), in S2R_BUILD.
cmake_minimum_required(VERSION 3.22)
project(ReSettlered2 C CXX)

get_filename_component(REPO "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# Debug APKs would build SDL3 with -O0; optimize SDL and its helpers too.
string(APPEND CMAKE_C_FLAGS_DEBUG " -O2")
string(APPEND CMAKE_CXX_FLAGS_DEBUG " -O2")

set(SDL_SHARED ON)
set(SDL_STATIC OFF)
set(SDL_TEST_LIBRARY OFF)
add_subdirectory("${SDL_SOURCE}" sdl)

file(GLOB RT_SRCS CONFIGURE_DEPENDS "${REPO}/runtime/*.c")
list(REMOVE_ITEM RT_SRCS "${REPO}/runtime/host_win32.c" "${REPO}/runtime/module_static.c")
file(GLOB RC_SRCS CONFIGURE_DEPENDS "${REPO}/recomp/*.c")
list(REMOVE_ITEM RC_SRCS "${REPO}/recomp/main.c")
file(GLOB CS_SRCS CONFIGURE_DEPENDS "${REPO}/third_party/capstone/*.c" "${REPO}/third_party/capstone/arch/X86/*.c")
set(THIRD_SRCS ${CS_SRCS} "${REPO}/third_party/tinycc/libtcc.c" "${REPO}/third_party/nuked-opl3/opl3.c"
    "${S2R_BUILD}/icon.c" "${S2R_BUILD}/fonts.c" "${REPO}/runtime/truetype.c")

add_library(main SHARED ${RT_SRCS} ${RC_SRCS} ${THIRD_SRCS})
target_include_directories(main PRIVATE "${REPO}/runtime" "${S2R_BUILD}"
    "${REPO}/third_party/capstone/include" "${REPO}/third_party/capstone" "${REPO}/third_party/tinycc")
target_compile_definitions(main PRIVATE CAPSTONE_HAS_X86 CAPSTONE_USE_SYS_DYN_MEM)
# optimised in debug builds too: the launcher's drawing and the translation
# are slow without
target_compile_options(main PRIVATE -O2 -std=gnu11 -fno-strict-aliasing -fwrapv
    $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations
    -Wno-missing-field-initializers>)
# code from elsewhere is built as it comes, as in the Makefile
set_source_files_properties(${THIRD_SRCS} PROPERTIES COMPILE_OPTIONS -w)
target_link_libraries(main PRIVATE SDL3::SDL3-shared m log android)
