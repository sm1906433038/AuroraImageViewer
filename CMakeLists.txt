cmake_minimum_required(VERSION 3.20)
project(ImageViewer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(MSVC)
    add_compile_options(/W4 /utf-8 /EHsc)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui)

set(SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/ImageCanvas.cpp
    src/CropOverlay.cpp
    src/FolderNavigator.cpp
    src/FavoritesStore.cpp
)

set(HEADERS
    src/MainWindow.h
    src/ImageCanvas.h
    src/CropOverlay.h
    src/FolderNavigator.h
    src/FavoritesStore.h
)

set(RESOURCES
    resources/resources.qrc
)

add_executable(${PROJECT_NAME} WIN32 ${SOURCES} ${HEADERS} ${RESOURCES})

# Embed app icon into .exe (Explorer, taskbar, alt-tab)
if(WIN32)
    set(APP_ICO "${CMAKE_SOURCE_DIR}/resources/icons/app.ico")
    set(APP_RC  "${CMAKE_SOURCE_DIR}/resources/icons/app.rc")
    if(EXISTS "${APP_ICO}")
        set_source_files_properties("${APP_RC}" PROPERTIES OBJECT_DEPENDS "${APP_ICO}")
        target_sources(${PROJECT_NAME} PRIVATE "${APP_RC}")
    endif()
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
    shlwapi
    shell32
)

target_include_directories(${PROJECT_NAME} PRIVATE src)

# windeployqt
if(WIN32)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT6_INSTALL_PREFIX}/bin")
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    --no-system-d3d-compiler
                    --no-opengl-sw
                    "$<TARGET_FILE:${PROJECT_NAME}>"
            COMMENT "Running windeployqt")
    endif()
endif()