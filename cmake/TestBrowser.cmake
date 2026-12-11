if(NOT EXISTS "${HELPER}")
    message(FATAL_ERROR "Build SampleSurfBrowser before running the navigation test")
endif()
execute_process(
    COMMAND "${HELPER}" --samplesurf-smoke-test
    TIMEOUT 60
    RESULT_VARIABLE result
)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Sandboxed CEF navigation test failed (exit: ${result})")
endif()
