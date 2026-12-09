cmake_minimum_required(VERSION 3.20)
project(unishop_bug_lab VERSION 0.2.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)
option(ENABLE_COVERAGE "Enable GCC coverage instrumentation" OFF)
option(BUILD_FUZZERS "Build libFuzzer target with Clang" OFF)
option(ENABLE_MULL "Instrument the unishop library with the Mull plugin" OFF)
set(MULL_PLUGIN "" CACHE FILEPATH "Path to mull-ir-frontend-<LLVM version>")
set(MULL_KDF_ITERATIONS "10" CACHE STRING
    "PBKDF2 iterations for Mull builds only (normal builds use 10000)")

add_library(unishop
    src/product.c
    src/cart.c
    src/pricing.c
    src/auth.c
    src/order.c
    src/storage.c
    src/files.c
)
target_include_directories(unishop PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(unishop PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
target_link_libraries(unishop PUBLIC m)

if(ENABLE_MULL)
    if(NOT MULL_PLUGIN)
        message(FATAL_ERROR
            "ENABLE_MULL requires -DMULL_PLUGIN=/usr/lib/mull-ir-frontend-<N>")
    endif()
    target_compile_options(unishop PRIVATE
        -O0 -g -grecord-command-line -fpass-plugin=${MULL_PLUGIN})
    target_compile_definitions(unishop PRIVATE
        US_KDF_ITERATIONS=${MULL_KDF_ITERATIONS})
endif()

if(ENABLE_SANITIZERS)
    target_compile_options(unishop PUBLIC -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined)
    target_link_options(unishop PUBLIC -fsanitize=address,undefined)
endif()

if(ENABLE_COVERAGE)
    target_compile_options(unishop PUBLIC -O0 -g --coverage)
    target_link_options(unishop PUBLIC --coverage)
endif()

add_executable(unishop_cli src/main.c)
target_link_libraries(unishop_cli PRIVATE unishop)

include(CTest)
if(BUILD_TESTING)
    add_executable(unishop_tests
        tests/test_main.c
        tests/test_util.c
        tests/test_product_cart.c
        tests/test_pricing.c
        tests/test_auth.c
        tests/test_order.c
        tests/test_storage_files.c
        tests/test_fuzz.c
        tests/test_mutation_regressions.c
        tests/test_mull_regressions.c
        tests/test_integration.c
    )
    target_link_libraries(unishop_tests PRIVATE unishop)
    target_compile_definitions(unishop_tests PRIVATE _POSIX_C_SOURCE=200809L)
    target_compile_options(unishop_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME unishop_tests COMMAND unishop_tests)
    add_test(NAME unishop_cli COMMAND unishop_cli)
endif()

if(BUILD_FUZZERS)
    if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "BUILD_FUZZERS requires Clang")
    endif()
    target_compile_options(unishop PRIVATE
        -g -O1 -fsanitize=fuzzer-no-link,address,undefined)
    target_link_options(unishop PUBLIC -fsanitize=address,undefined)
    add_executable(fuzz_import fuzz/fuzz_import.c)
    target_link_libraries(fuzz_import PRIVATE unishop)
    target_compile_options(fuzz_import PRIVATE -g -O1 -fsanitize=fuzzer,address,undefined)
    target_link_options(fuzz_import PRIVATE -fsanitize=fuzzer,address,undefined)
endif()
