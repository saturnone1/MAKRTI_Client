if(NOT DEFINED Python3_EXECUTABLE OR NOT EXISTS "${Python3_EXECUTABLE}")
    message(FATAL_ERROR "Python3_EXECUTABLE is missing")
endif()
foreach(required FDD BINDINGS OUTPUT_DIR SOURCE_DIR)
    if(NOT DEFINED ${required})
        message(FATAL_ERROR "${required} is required")
    endif()
endforeach()
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${SOURCE_DIR}/tools/validate-fom.py"
            --fdd "${FDD}" --bindings "${BINDINGS}"
    RESULT_VARIABLE validate_result)
if(NOT validate_result EQUAL 0)
    message(FATAL_ERROR "FOM validation failed: ${validate_result}")
endif()
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${SOURCE_DIR}/tools/generate-bindings.py"
            --fdd "${FDD}" --bindings "${BINDINGS}" --output "${OUTPUT_DIR}"
    RESULT_VARIABLE generate_result)
if(NOT generate_result EQUAL 0)
    message(FATAL_ERROR "FOM binding generation failed: ${generate_result}")
endif()
