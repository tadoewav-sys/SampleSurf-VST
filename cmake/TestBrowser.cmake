if(NOT EXISTS "${HELPER}")
    message(FATAL_ERROR "Build SampleSurfBrowser before running the navigation test")
endif()
execute_process(
    COMMAND "${HELPER}" --samplesurf-smoke-test
    TIMEOUT 60
    RESULT_VARIABLE result
)
if(result STREQUAL "38")
    message(FATAL_ERROR "Chromium relaunched without administrator privileges (exit 38). Run CTest in a PowerShell window opened without Run as administrator.")
elseif(NOT result STREQUAL "0")
    message(FATAL_ERROR "Sandboxed CEF navigation test failed (exit: ${result})")
endif()
