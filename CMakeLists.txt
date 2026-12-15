cmake_minimum_required(VERSION 3.25)

project(OpenStereo VERSION 0.1.0 LANGUAGES CXX)

option(OPENSTEREO_BUILD_TESTS "Build OpenStereo tests" ON)

add_library(openstereo_dsp
    src/core/AudioEngine.cpp
    src/core/DuplexAudioEngine.cpp
    src/dsp/GainProcessor.cpp
    src/dsp/LevelMeter.cpp
)
target_include_directories(openstereo_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(openstereo_dsp PUBLIC cxx_std_20)

if(WIN32)
    target_sources(openstereo_dsp PRIVATE
        src/platform/windows/WasapiCaptureDevice.cpp
        src/platform/windows/WasapiDeviceEnumerator.cpp
        src/platform/windows/WasapiRenderDevice.cpp
    )
    target_link_libraries(openstereo_dsp PRIVATE ole32 uuid)
endif()

if(MSVC)
    target_compile_options(openstereo_dsp PRIVATE /W4 /permissive-)
else()
    target_compile_options(openstereo_dsp PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(OPENSTEREO_BUILD_TESTS)
    enable_testing()
    add_executable(openstereo_tests tests/test_main.cpp)
    target_link_libraries(openstereo_tests PRIVATE openstereo_dsp)
    add_test(NAME openstereo_tests COMMAND openstereo_tests)
endif()
