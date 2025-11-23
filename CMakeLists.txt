cmake_minimum_required(VERSION 3.10)

# Projektname dynamisch aus dem Ordnernamen ableiten
get_filename_component(PROJECT_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)
project(${PROJECT_NAME} C)
set(CMAKE_C_STANDARD 99)

set(CMAKE_EXPORT_COMPILE_COMMANDS on)

# --- Build-Optionen ---

# Set a default build type if none was specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  message(STATUS "Setting build type to 'Debug' as none was specified.")
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose build type: Debug, ASan, Release" FORCE)
endif()

# Option zum Aktivieren/Deaktivieren von SIMD
option(USE_SIMD "Enable SIMD-specific optimizations" ON)


# --- Globale Compiler-Flags ---

add_compile_options(-fdiagnostics-color=never)

# Compiler warnings and build-type specific flags (for GCC/Clang)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
    
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        message(STATUS "Debug build: Enabling debug symbols for GDB.")
        add_compile_definitions(DEBUG)
        add_compile_options(-g -O0)

    elseif(CMAKE_BUILD_TYPE STREQUAL "ASan")
        message(STATUS "ASan build: Enabling sanitizers and debug symbols.")
        add_compile_definitions(DEBUG)
        add_compile_options(-fsanitize=address,leak,undefined -fno-omit-frame-pointer -g -O0)
        add_link_options(-fsanitize=address,leak,undefined)

    elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
        message(STATUS "Release build: Enabling optimizations.")
        add_compile_options(-O3 -DNDEBUG)

    endif()
endif()

# Include the module to check for CPU features
include(CheckCCompilerFlag)

# Architektur-spezifische SIMD-Flags hinzufügen, wenn die Option aktiviert ist
if(USE_SIMD)
    # Erlaube dem Benutzer, den SIMD-Level auszuwählen (z.B. über CMake-Presets)
    set(SIMD_LEVEL "SSE4.1" CACHE STRING "Choose SIMD level: None, SSE4.1, AVX2")
    message(STATUS "SIMD is enabled. Selected level: ${SIMD_LEVEL}")

    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64")
        if(SIMD_LEVEL STREQUAL "AVX2")
            check_c_compiler_flag("-mavx2" COMPILER_SUPPORTS_AVX2)
            if(COMPILER_SUPPORTS_AVX2)
                message(STATUS "Compiler supports AVX2. Enabling AVX2 optimizations.")
                add_compile_options(-mavx2)
            endif()
        elseif(SIMD_LEVEL STREQUAL "SSE4.1")
            check_c_compiler_flag("-msse4.1" COMPILER_SUPPORTS_SSE4_1)
            if(COMPILER_SUPPORTS_SSE4_1)
                message(STATUS "Compiler supports SSE4.1. Enabling SSE4.1 optimizations.")
                add_compile_options(-msse4.1)
            endif()
        endif()
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64")
        message(STATUS "AArch64 architecture detected, NEON is enabled by default.")
    endif()
endif()

# Allow user to override CHECKPOINTS_GRANULARITY for benchmarks
set(CHECKPOINTS_GRANULARITY 512 CACHE STRING "Granularity for UTF-8 character index checkpoints")
message(STATUS "Using CHECKPOINTS_GRANULARITY: ${CHECKPOINTS_GRANULARITY}")

add_compile_definitions(_XOPEN_SOURCE=700)

file(GLOB_RECURSE str8_SRC CONFIGURE_DEPENDS "src/*.c" "src/*/*.c")

add_library(str8 STATIC ${str8_SRC})

# Add the granularity as a compile definition to the str8 library
# This makes the -DCHECKPOINTS_GRANULARITY=... CMake variable effective
target_compile_definitions(str8 PUBLIC "CHECKPOINTS_GRANULARITY=${CHECKPOINTS_GRANULARITY}")

# target_link_libraries(str8 PRIVATE utf8_helper)
target_include_directories(str8 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})


# CTest-Unterstützung aktivieren
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    enable_testing()
    # --- Add tests ---
    add_subdirectory(tests)
endif()

# Erstelle einen Symlink für compile_commands.json im Projekt-Stammverzeichnis
execute_process(
    COMMAND ${CMAKE_COMMAND} -E create_symlink
            ${CMAKE_BINARY_DIR}/compile_commands.json
            ${CMAKE_SOURCE_DIR}/compile_commands.json)
