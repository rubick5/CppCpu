cmake_minimum_required(VERSION 3.20)
project(cppcpu LANGUAGES CXX)

# Usage:
#   cmake -S . -B build              configure (once, or after editing this file)
#   cmake --build build              build everything + compile-check every header
#   cmake --build build --target check   build, then run every test
#   ctest --test-dir build -R decode     run only tests whose name matches "decode"
#   ./build/cppcpu                   run the simulator
#   ./build/decode_test              run one test binary directly
#   cmake --build build --target run_fibonacci   compile and run programs/fibonacci.c
#
# New files are picked up automatically (CONFIGURE_DEPENDS re-scans the folders
# on every build), so nothing here needs editing when you add a file:
#   src/**/*.cpp        -> compiled into the simulator core
#   test/**/*_test.cpp  -> each becomes its own test executable with its own main()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # for clangd / editor autocomplete

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Warnings for every target below. A function that can fall off its end
# without returning is undefined behaviour, so that one is a hard error.
add_compile_options(-Wall -Wextra -pedantic -Werror=return-type)

# --- simulator core: every .cpp under src/ except main.cpp -------------------
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(cppcpu_core STATIC ${CORE_SOURCES})
target_include_directories(cppcpu_core PUBLIC src)

# --- simulator executable ----------------------------------------------------
add_executable(cppcpu src/main.cpp)
target_link_libraries(cppcpu PRIVATE cppcpu_core)

# --- C programs to run on the simulator --------------------------------------
# programs/foo.c gets a target that compiles it for RV32I and runs it:
#   cmake --build --preset dev --target run_foo
# This needs LLVM (clang, llvm-objcopy, llvm-nm) and its linker, ld.lld. Without
# them there are just no run_* targets. If they're installed somewhere unusual:
#   cmake --preset dev -DRISCV_OBJCOPY=/path/to/llvm-objcopy -DRISCV_LLD=/path/to/ld.lld
add_executable(run_program tools/run_program.cpp)
target_link_libraries(run_program PRIVATE cppcpu_core)

# Homebrew's folders come first because it keeps llvm off the PATH; then the PATH
# is searched, then Debian/Ubuntu's versioned folders. clang has to come from the
# same folder as llvm-objcopy: on a Mac, the one on the PATH is Apple's, which
# can't target RISC-V.
file(GLOB VERSIONED_LLVM_BINS /usr/lib/llvm-*/bin)
find_program(RISCV_OBJCOPY llvm-objcopy
             HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin
             PATHS ${VERSIONED_LLVM_BINS})
get_filename_component(RISCV_LLVM_BIN "${RISCV_OBJCOPY}" DIRECTORY)
find_program(RISCV_LLD ld.lld
             HINTS /opt/homebrew/opt/lld/bin /usr/local/opt/lld/bin ${RISCV_LLVM_BIN}
             PATHS ${VERSIONED_LLVM_BINS})
if(RISCV_OBJCOPY AND RISCV_LLD AND EXISTS ${RISCV_LLVM_BIN}/clang)
    set(HAVE_RISCV_TOOLS ON)
    set(BUILD_PROGRAM ${CMAKE_CURRENT_SOURCE_DIR}/programs/build_program.sh)
    set(PROGRAM_SETUP ${CMAKE_CURRENT_SOURCE_DIR}/setup/start.s
                      ${CMAKE_CURRENT_SOURCE_DIR}/setup/link.ld)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/programs)
    file(GLOB PROGRAM_SOURCES CONFIGURE_DEPENDS programs/*.c)
    foreach(program_src ${PROGRAM_SOURCES})
        get_filename_component(program_name ${program_src} NAME_WE)
        set(program_bin ${CMAKE_CURRENT_BINARY_DIR}/programs/${program_name}.bin)
        add_custom_command(OUTPUT ${program_bin}
            COMMAND ${BUILD_PROGRAM} ${RISCV_LLVM_BIN} ${RISCV_LLD} ${program_src} ${program_bin}
            DEPENDS ${program_src} ${BUILD_PROGRAM} ${PROGRAM_SETUP}
            VERBATIM)
        add_custom_target(run_${program_name}
            COMMAND run_program ${program_bin}
            DEPENDS ${program_bin}
            USES_TERMINAL VERBATIM)
    endforeach()
else()
    message(STATUS "LLVM or ld.lld not found: no run_* targets for programs/*.c")
endif()

# --- tests: one executable per test/**/*_test.cpp ---------------------------
# A test passes if its main() returns 0, fails otherwise.
enable_testing()
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS test/*_test.cpp)
set(TEST_TARGETS)
foreach(test_src ${TEST_SOURCES})
    get_filename_component(test_name ${test_src} NAME_WE)
    add_executable(${test_name} ${test_src})
    target_link_libraries(${test_name} PRIVATE cppcpu_core)
    target_include_directories(${test_name} PRIVATE test)
    add_test(NAME ${test_name} COMMAND ${test_name})
    list(APPEND TEST_TARGETS ${test_name})
endforeach()

# --- official riscv-tests (rv32ui) --------------------------------------------
# One test per RV32I instruction, written by the RISC-V project. Off by default
# because turning it on downloads them (once, into build/_deps):
#   cmake --preset dev -DRISCV_TESTS=ON
#   ctest --preset dev -R rv32ui
# "exited with code 1007" means case 7 failed: look for test_7 in the disassembly
# of build/riscv_tests/<name>.elf. setup/riscv_test.h has their startup code.
option(RISCV_TESTS "Download and run the official riscv-tests" OFF)
if(RISCV_TESTS AND NOT HAVE_RISCV_TOOLS)
    message(WARNING "RISCV_TESTS needs LLVM and ld.lld, which weren't found: skipping them")
elseif(RISCV_TESTS)
    include(FetchContent)
    set(RISCV_TESTS_COMMIT d11abcf43810c3f3abcb3e033d4b7de165cd07e7)
    FetchContent_Declare(riscv_tests
        URL https://github.com/riscv-software-src/riscv-tests/archive/${RISCV_TESTS_COMMIT}.tar.gz
        URL_HASH SHA256=ba1cc2b16b40ff8e0b61b785f51bbbffe745b5300e48134b3ecdeb3d93889ada
        DOWNLOAD_EXTRACT_TIMESTAMP ON)
    FetchContent_MakeAvailable(riscv_tests)

    file(GLOB RISCV_TEST_SOURCES ${riscv_tests_SOURCE_DIR}/isa/rv32ui/*.S)
    # fence.i is a separate extension (Zifencei), not part of RV32I.
    list(FILTER RISCV_TEST_SOURCES EXCLUDE REGEX "/fence_i\\.S$")
    set(RISCV_TEST_DIR ${CMAKE_CURRENT_BINARY_DIR}/riscv_tests)
    file(MAKE_DIRECTORY ${RISCV_TEST_DIR})
    set(RISCV_TEST_BINS)
    foreach(riscv_test_src ${RISCV_TEST_SOURCES})
        get_filename_component(riscv_test_name ${riscv_test_src} NAME_WE)
        set(riscv_test_out ${RISCV_TEST_DIR}/${riscv_test_name})
        # The same compile, link and strip steps as build_program.sh, but without
        # start.s, since each test has its own _start.
        add_custom_command(OUTPUT ${riscv_test_out}.bin
            COMMAND ${RISCV_LLVM_BIN}/clang --target=riscv32 -march=rv32i -mabi=ilp32
                    -I${CMAKE_CURRENT_SOURCE_DIR}/setup
                    -I${riscv_tests_SOURCE_DIR}/isa/macros/scalar
                    -c ${riscv_test_src} -o ${riscv_test_out}.o
            COMMAND ${RISCV_LLD} -m elf32lriscv --no-relax
                    -T ${CMAKE_CURRENT_SOURCE_DIR}/setup/link.ld
                    ${riscv_test_out}.o -o ${riscv_test_out}.elf
            COMMAND ${RISCV_OBJCOPY} -O binary ${riscv_test_out}.elf ${riscv_test_out}.bin
            DEPENDS ${riscv_test_src}
                    ${CMAKE_CURRENT_SOURCE_DIR}/setup/riscv_test.h
                    ${CMAKE_CURRENT_SOURCE_DIR}/setup/link.ld
            VERBATIM)
        list(APPEND RISCV_TEST_BINS ${riscv_test_out}.bin)
        add_test(NAME rv32ui_${riscv_test_name} COMMAND run_program ${riscv_test_out}.bin)
        set_tests_properties(rv32ui_${riscv_test_name} PROPERTIES
            PASS_REGULAR_EXPRESSION "exited with code 0\n")
    endforeach()
    add_custom_target(riscv_tests ALL DEPENDS ${RISCV_TEST_BINS})
    list(APPEND TEST_TARGETS riscv_tests run_program)
endif()

# --- header check: every header must compile on its own and twice in a row --
# Catches a header that doesn't #include what it uses, and a missing
# #pragma once. Runs as part of every normal build.
file(GLOB_RECURSE ALL_HEADERS CONFIGURE_DEPENDS
     src/*.h src/*.hpp test/*.h test/*.hpp)
set(HEADER_CHECK_SOURCES)
foreach(header ${ALL_HEADERS})
    file(RELATIVE_PATH rel ${CMAKE_CURRENT_SOURCE_DIR} ${header})
    set(check_src ${CMAKE_CURRENT_BINARY_DIR}/header_check/${rel}.cpp)
    # file(GENERATE) only rewrites when the content changes, so no needless rebuilds.
    file(GENERATE OUTPUT ${check_src} CONTENT
         "// included twice: a redefinition error here means a missing #pragma once\n#include \"${header}\"\n#include \"${header}\"\n")
    list(APPEND HEADER_CHECK_SOURCES ${check_src})
endforeach()
if(HEADER_CHECK_SOURCES)
    add_library(header_check OBJECT ${HEADER_CHECK_SOURCES})
    target_include_directories(header_check PRIVATE src test)
endif()

# --- check: build everything, then run all tests -----------------------------
add_custom_target(check
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    USES_TERMINAL)
add_dependencies(check cppcpu ${TEST_TARGETS})
if(TARGET header_check)
    add_dependencies(check header_check)
endif()
