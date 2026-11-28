# Unit and integration tests for memscope_core.

add_executable(test_elf_sections test_elf_sections.c)
target_link_libraries(test_elf_sections PRIVATE memscope_core)
target_compile_options(test_elf_sections PRIVATE ${MEMSCOPE_WARNINGS})

add_executable(test_elf_errors test_elf_errors.c)
target_link_libraries(test_elf_errors PRIVATE memscope_core)
target_compile_options(test_elf_errors PRIVATE ${MEMSCOPE_WARNINGS})
add_test(NAME elf_error_codes COMMAND test_elf_errors
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(test_mcu_db test_mcu_db.c)
target_link_libraries(test_mcu_db PRIVATE memscope_core)
target_compile_options(test_mcu_db PRIVATE ${MEMSCOPE_WARNINGS})
add_test(NAME mcu_db COMMAND test_mcu_db
    ${PROJECT_SOURCE_DIR}/data/mcu_db.csv
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mcu_db_malformed.csv
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(test_analyzer_core test_analyzer_core.c)
target_link_libraries(test_analyzer_core PRIVATE memscope_core)
target_compile_options(test_analyzer_core PRIVATE ${MEMSCOPE_WARNINGS})
if(NOT MSVC)
    target_link_libraries(test_analyzer_core PRIVATE m)
endif()
add_test(NAME analyzer_core COMMAND test_analyzer_core)

# GUI smoke test: window builds and exits. Skipped without a display.
if(MEMSCOPE_BUILD_GUI)
    add_test(NAME gui_smoke COMMAND memscope --smoke-test)
    set_tests_properties(gui_smoke PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 20)
endif()

# Cross-compiled firmware fixture. Skipped without the ARM toolchain.
find_program(ARM_GCC arm-none-eabi-gcc)
find_program(ARM_SIZE arm-none-eabi-size)

if(ARM_GCC AND ARM_SIZE)
    set(FIRMWARE_ELF ${CMAKE_CURRENT_BINARY_DIR}/firmware.elf)
    add_custom_command(
        OUTPUT ${FIRMWARE_ELF}
        COMMAND ${ARM_GCC} -mcpu=cortex-m3 -mthumb -nostdlib -O1 -std=c11
                -Wall -Wextra -Wpedantic -Wl,-e,reset_handler
                ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/firmware.c
                -o ${FIRMWARE_ELF}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/firmware.c
        COMMENT "Building ARM test firmware"
        VERBATIM
    )
    add_custom_target(test_firmware ALL DEPENDS ${FIRMWARE_ELF})

    add_test(NAME elf_sections_vs_size
        COMMAND ${CMAKE_COMMAND}
            -DSIZE_TOOL=${ARM_SIZE}
            -DFIRMWARE=${FIRMWARE_ELF}
            -DTEST_EXE=$<TARGET_FILE:test_elf_sections>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_sections.cmake
    )

    # A2 -> A3 -> A4 chain on the firmware fixture.
    add_executable(test_pipeline test_pipeline.c)
    target_link_libraries(test_pipeline PRIVATE memscope_core)
    target_compile_options(test_pipeline PRIVATE ${MEMSCOPE_WARNINGS})
    if(NOT MSVC)
        target_link_libraries(test_pipeline PRIVATE m)
    endif()
    add_test(NAME pipeline COMMAND test_pipeline
        ${FIRMWARE_ELF} ${PROJECT_SOURCE_DIR}/data/mcu_db.csv)
else()
    message(STATUS "arm-none-eabi toolchain not found, firmware test skipped")
endif()
