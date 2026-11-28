# Runs arm-none-eabi-size -A on FIRMWARE and passes the reported section
# sizes to TEST_EXE. Inputs: SIZE_TOOL, FIRMWARE, TEST_EXE.

execute_process(
    COMMAND ${SIZE_TOOL} -A ${FIRMWARE}
    OUTPUT_VARIABLE size_out
    RESULT_VARIABLE size_rc
)
if(NOT size_rc EQUAL 0)
    message(FATAL_ERROR "${SIZE_TOOL} failed: ${size_rc}")
endif()

set(size_out "\n${size_out}")
foreach(sec text data bss rodata)
    if(size_out MATCHES "\n\\.${sec}[ \t]+([0-9]+)")
        set(expected_${sec} ${CMAKE_MATCH_1})
    else()
        set(expected_${sec} 0)
    endif()
endforeach()

execute_process(
    COMMAND ${TEST_EXE} ${FIRMWARE}
            ${expected_text} ${expected_data} ${expected_bss} ${expected_rodata}
    RESULT_VARIABLE test_rc
)
if(NOT test_rc EQUAL 0)
    message(FATAL_ERROR "section size check failed")
endif()
