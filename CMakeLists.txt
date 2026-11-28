cmake_minimum_required(VERSION 3.16)

project(memscope VERSION 0.1.0 LANGUAGES C)

option(MEMSCOPE_BUILD_GUI "Build the GTK 3 desktop application" ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set(MEMSCOPE_WARNINGS -Wall -Wextra -Wpedantic)
elseif(MSVC)
    set(MEMSCOPE_WARNINGS /W4)
endif()

# Core library: A2 elf_parser, A3 mcu_db, A4 analyzer_core. No GTK.
add_library(memscope_core STATIC
    src/elf_parser.c
    src/mcu_db.c
    src/analyzer_core.c
)
target_include_directories(memscope_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(memscope_core PRIVATE ${MEMSCOPE_WARNINGS})

# Desktop application: main and gui, A1 and A5.
if(MEMSCOPE_BUILD_GUI)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)

    add_executable(memscope
        src/main.c
        src/gui.c
    )
    target_link_libraries(memscope PRIVATE memscope_core PkgConfig::GTK3)
    target_compile_options(memscope PRIVATE ${MEMSCOPE_WARNINGS})
    # Read the database straight from the source tree when it exists.
    target_compile_definitions(memscope PRIVATE
        MEMSCOPE_SOURCE_DB="${CMAKE_CURRENT_SOURCE_DIR}/data/mcu_db.csv")

    # MCU database is read at runtime from the executable directory.
    # A separate target runs on every build, so CSV edits are copied even
    # when the executable itself is up to date.
    add_custom_target(mcu_db_data ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_CURRENT_SOURCE_DIR}/data/mcu_db.csv
                $<TARGET_FILE_DIR:memscope>/mcu_db.csv
        COMMENT "Updating mcu_db.csv next to memscope"
        VERBATIM
    )
    add_dependencies(mcu_db_data memscope)
endif()

enable_testing()
add_subdirectory(tests)
