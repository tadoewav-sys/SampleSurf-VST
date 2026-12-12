if(NOT EXISTS "${SOURCE}/SampleSurfBrowser.exe" OR NOT EXISTS "${SOURCE}/libcef.dll")
    message(FATAL_ERROR "Build the CEF helper before staging its runtime")
endif()
file(MAKE_DIRECTORY "${DESTINATION}")
file(COPY "${SOURCE}/" DESTINATION "${DESTINATION}"
    PATTERN "*.pdb" EXCLUDE
    PATTERN "*.lib" EXCLUDE
    PATTERN "*.exp" EXCLUDE)
execute_process(
    COMMAND icacls "${DESTINATION}" /grant "*S-1-15-2-2:(OI)(CI)(RX)"
    COMMAND_ERROR_IS_FATAL ANY)
