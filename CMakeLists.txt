cmake_minimum_required(VERSION 3.22)

# Windows: 실행 파일 하나로 돌아가도록 MSVC 런타임을 정적으로 링크
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(RiffStudio VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(RiffStudio
    PRODUCT_NAME "RiffStudio"
    COMPANY_NAME "RiffStudio"
    VERSION ${PROJECT_VERSION})

target_sources(RiffStudio PRIVATE Source/Main.cpp Source/Ui.cpp)

target_compile_definitions(RiffStudio PRIVATE
    JUCE_ASIO=1                 # ASIO 드라이버 지원 (JUCE에 포함된 GPLv3 ASIO 헤더 사용)
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:RiffStudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:RiffStudio,JUCE_VERSION>")

target_link_libraries(RiffStudio
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(RiffStudio PRIVATE /utf-8)
endif()
