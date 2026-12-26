cmake_minimum_required(VERSION 3.22)

project(VisualNovelTPU)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Берём установленную SFML 3, а если её нет, скачиваем и собираем вместе с игрой
find_package(SFML 3 QUIET COMPONENTS Graphics Window System Audio)

if(NOT SFML_FOUND)
    message(STATUS "SFML 3 not found: downloading and building it (the first build takes a few minutes)")
    include(FetchContent)
    set(BUILD_SHARED_LIBS OFF)
    set(SFML_BUILD_NETWORK OFF)
    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 3.0.2
        GIT_SHALLOW ON
    )
    FetchContent_MakeAvailable(SFML)
endif()

add_executable(VisualNovelTPU
    main.cpp
    game.cpp
    menu.cpp
    DialogPanel.cpp
    2d.cpp
)

target_include_directories(VisualNovelTPU SYSTEM PRIVATE third_party)

target_link_libraries(VisualNovelTPU PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
    SFML::Audio
)

if(MSVC)
    # Исходники в UTF-8, иначе русские строки в Visual Studio превратятся в кракозябры
    target_compile_options(VisualNovelTPU PRIVATE /utf-8)
    set_property(TARGET VisualNovelTPU PROPERTY VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT VisualNovelTPU)
endif()
