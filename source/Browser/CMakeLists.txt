if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "The SampleSurf browser helper requires Windows x64 and MSVC")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/FetchCef.cmake")
samplesurf_fetch_cef("cef_binary_${SAMPLESURF_CEF_VERSION}_windows64_minimal"
    "2abb78fcd3b07ea0fb2014e3867a0902f19f1731" CEF_ROOT)

if(NOT EXISTS "${CEF_ROOT}/Release/bootstrap.exe")
    message(FATAL_ERROR "The pinned CEF distribution is missing its sandbox bootstrap")
endif()

# CEF 138+ supplies a sandboxed bootstrap executable which loads the app DLL.
set(USE_SANDBOX ON)
set(USE_ATL OFF)
set(CEF_RUNTIME_LIBRARY_FLAG "")
list(PREPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED MODULE)
add_subdirectory("${CEF_LIBCEF_DLL_WRAPPER_PATH}" libcef_dll_wrapper)

add_library(SampleSurfBrowserAudio STATIC SharedBrowserAudio.cpp)
target_include_directories(SampleSurfBrowserAudio PUBLIC "${PROJECT_SOURCE_DIR}/source")
add_library(SampleSurfBrowserProcess STATIC BrowserProcess.cpp)
target_link_libraries(SampleSurfBrowserProcess PUBLIC SampleSurfBrowserAudio)
target_include_directories(SampleSurfBrowserProcess PUBLIC "${PROJECT_SOURCE_DIR}/source")

ADD_LOGICAL_TARGET(SampleSurfCef "${CEF_LIB_RELEASE}" "${CEF_LIB_RELEASE}")
add_library(SampleSurfBrowser SHARED BrowserMain.cpp EmbeddedWindow.cpp)
SET_LIBRARY_TARGET_PROPERTIES(SampleSurfBrowser)
target_link_libraries(SampleSurfBrowser PRIVATE SampleSurfCef SampleSurfBrowserAudio libcef_dll_wrapper ${CEF_STANDARD_LIBS} ole32.lib)
set_target_properties(SampleSurfBrowser PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/browser/$<CONFIG>"
    VS_DEBUGGER_COMMAND "$<TARGET_FILE_DIR:SampleSurfBrowser>/SampleSurfBrowser.exe"
)

set(CEF_TARGET_OUT_DIR "$<TARGET_FILE_DIR:SampleSurfBrowser>")
COPY_FILES(SampleSurfBrowser "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR_RELEASE}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES(SampleSurfBrowser "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_SINGLE_FILE(SampleSurfBrowser "${CEF_ROOT}/Release/bootstrap.exe"
    "${CEF_TARGET_OUT_DIR}/SampleSurfBrowser.exe")
COPY_SINGLE_FILE(SampleSurfBrowser "${CEF_ROOT}/LICENSE.txt" "${CEF_TARGET_OUT_DIR}/CEF-LICENSE.txt")
SET_LPAC_ACLS(SampleSurfBrowser)

if(BUILD_TESTING)
    file(READ "${PROJECT_SOURCE_DIR}/tests/Fixtures/stereo-source.html" SAMPLESURF_AUDIO_FIXTURE)
    configure_file(BrowserFixture.h.in BrowserFixture.h @ONLY)
    target_include_directories(SampleSurfBrowser PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(SampleSurfBrowser PRIVATE SAMPLESURF_BROWSER_TEST_FIXTURE=1)
    add_test(NAME SampleSurf.Browser
        COMMAND "${CMAKE_COMMAND}"
            "-DHELPER=$<TARGET_FILE_DIR:SampleSurfBrowser>/SampleSurfBrowser.exe"
            -P "${PROJECT_SOURCE_DIR}/cmake/TestBrowser.cmake")
    set_tests_properties(SampleSurf.Browser PROPERTIES TIMEOUT 75)
endif()
