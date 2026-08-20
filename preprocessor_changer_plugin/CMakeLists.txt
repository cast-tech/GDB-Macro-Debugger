cmake_minimum_required(VERSION 3.13)
project(preprocessorChanger)

set(LLVM_EXPORT_SYMBOLS ON)

find_package(LLVM 14 REQUIRED CONFIG)
set(Clang_DIR "${LLVM_INSTALL_PREFIX}/lib/cmake/clang")
find_package(Clang REQUIRED CONFIG)

include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${CLANG_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default build type
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING
        "Build mode (Sanitize, or Release)"
        FORCE
    )
endif()

add_executable(preprocessorChanger preprocessorChanger.cpp macroArgAnalysis.cpp ../plugin_helpers/extra_flags_helper.cpp)

# Get required LLVM libraries using llvm-config
execute_process(
    COMMAND "${LLVM_TOOLS_BINARY_DIR}/llvm-config"
            --libs
            support
            core
            irreader
            bitreader
            bitwriter
            option
            demangle
    OUTPUT_VARIABLE LLVM_LIBS_RAW
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
)

separate_arguments(LLVM_LIBS_LIST NATIVE_COMMAND "${LLVM_LIBS_RAW}")

target_link_libraries(preprocessorChanger
    PRIVATE
    clang-cpp
    LLVM
    ${LLVM_LIBS_LIST}
)

if(CMAKE_BUILD_TYPE STREQUAL "Sanitize")
    message(STATUS "Building with sanitizers")

    target_compile_options(preprocessorChanger PRIVATE
        -O0
        -g
        -no-pie
        -DADDRESS_SANITIZE
        -fsanitize=address,leak,undefined
        -fno-sanitize=alignment
        -fno-omit-frame-pointer
    )

    target_link_options(preprocessorChanger PRIVATE
        -no-pie
        -fsanitize=address,leak,undefined
    )

elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    message(STATUS "Building Release")

    target_compile_options(preprocessorChanger PRIVATE
        -O2
    )

    target_link_options(preprocessorChanger PRIVATE
        -s
    )
endif()
