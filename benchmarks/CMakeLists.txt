cmake_minimum_required(VERSION 3.16)
include(FetchContent)

project(ckpool_benchmarks C CXX)

if(NOT CMAKE_BUILD_TYPE)
  # Optimised code with debug symbols, so CodSpeed flame graphs show function names
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CKPOOL_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# Bundled jansson, built the same way the autotools build links it (static)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)
set(JANSSON_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(JANSSON_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JANSSON_WITHOUT_TESTS ON CACHE BOOL "" FORCE)
set(JANSSON_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${CKPOOL_SRC}/jansson-2.14 jansson EXCLUDE_FROM_ALL)

set(BENCHMARK_DOWNLOAD_DEPENDENCIES ON)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  google_benchmark
  GIT_REPOSITORY https://github.com/CodSpeedHQ/codspeed-cpp
  GIT_TAG v3.0.1
  SOURCE_SUBDIR google_benchmark
)
FetchContent_MakeAvailable(google_benchmark)

# config.h normally comes from ./configure. The benchmarks use the portable C
# sha256 (no yasm assembly) so results do not depend on the build machine's CPU.
include(CheckIncludeFile)
check_include_file(byteswap.h HAVE_BYTESWAP_H)
check_include_file(endian.h HAVE_ENDIAN_H)
check_include_file(sys/endian.h HAVE_SYS_ENDIAN_H)
check_include_file(linux/un.h HAVE_LINUX_UN_H)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/../configure.ac CKPOOL_AC_INIT REGEX "^AC_INIT")
string(REGEX REPLACE "^AC_INIT\\(\\[([^]]*)\\],\\[([^]]*)\\].*" "\\1" CKPOOL_PACKAGE "${CKPOOL_AC_INIT}")
string(REGEX REPLACE "^AC_INIT\\(\\[([^]]*)\\],\\[([^]]*)\\].*" "\\2" CKPOOL_VERSION "${CKPOOL_AC_INIT}")
configure_file(config.h.cmake ${CMAKE_CURRENT_BINARY_DIR}/generated/config.h)

# Everything that makes up the ckpool binary. stratifier.c is compiled through
# ckpool_shim.c so the benchmarks can call its static functions.
add_library(ckpool_core STATIC
  ${CKPOOL_SRC}/libckpool.c
  ${CKPOOL_SRC}/sha2.c
  ${CKPOOL_SRC}/bitcoin.c
  ${CKPOOL_SRC}/generator.c
  ${CKPOOL_SRC}/connector.c
  ${CKPOOL_SRC}/ckpool.c
  ckpool_shim.c
)
set_source_files_properties(${CKPOOL_SRC}/ckpool.c PROPERTIES COMPILE_DEFINITIONS "main=ckpool_main")
target_compile_definitions(ckpool_core PRIVATE _GNU_SOURCE HAVE_CONFIG_H)
target_compile_options(ckpool_core PRIVATE -w)
target_include_directories(ckpool_core PUBLIC
  ${CMAKE_CURRENT_BINARY_DIR}/generated
  ${CKPOOL_SRC}
  # Generated jansson_config.h first, in case ./configure left one in the source tree
  ${CMAKE_CURRENT_BINARY_DIR}/jansson/include
  ${CKPOOL_SRC}/jansson-2.14/src
)
target_link_libraries(ckpool_core PUBLIC jansson m pthread rt)

add_executable(ckpool_bench ckpool_bench.cpp)
target_link_libraries(ckpool_bench PRIVATE ckpool_core benchmark::benchmark)
