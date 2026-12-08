cmake_minimum_required(VERSION 3.24)

project(ImagineStudio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Concurrent Test)

add_library(imagine_core STATIC
    src/core/Types.h
    src/core/PromptComposer.h
    src/core/PromptComposer.cpp
    src/core/CharacterManager.h
    src/core/CharacterManager.cpp
    src/core/ProjectSerializer.h
    src/core/ProjectSerializer.cpp
    src/core/GpuSafetyMonitor.h
    src/core/GpuSafetyMonitor.cpp
    src/core/MangaPostProcessor.h
    src/core/MangaPostProcessor.cpp
    src/core/PageCompositor.h
    src/core/PageCompositor.cpp
    src/core/StoryBeatPlanner.h
    src/core/StoryBeatPlanner.cpp
    src/engine/SdCppServerClient.h
    src/engine/SdCppServerClient.cpp
    src/engine/GenerationQueue.h
    src/engine/GenerationQueue.cpp
    src/engine/ModelCatalog.h
    src/engine/ModelCatalog.cpp
)

target_include_directories(imagine_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(imagine_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Concurrent
)

add_executable(ImagineStudio WIN32
    src/main.cpp
    src/ui/Theme.h
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/StartPageWidget.h
    src/ui/StartPageWidget.cpp
    src/ui/CharacterVaultWidget.h
    src/ui/CharacterVaultWidget.cpp
    src/ui/PageCanvasWidget.h
    src/ui/PageCanvasWidget.cpp
    src/ui/ModelManagerDialog.h
    src/ui/ModelManagerDialog.cpp
    src/ui/SafetySettingsDialog.h
    src/ui/SafetySettingsDialog.cpp
    src/ui/GalleryWidget.h
    src/ui/GalleryWidget.cpp
)

target_link_libraries(ImagineStudio PRIVATE
    imagine_core
    Qt6::Widgets
)

if(WIN32)
    # Deploy Qt runtime and MinGW DLLs next to ImagineStudio.exe when windeployqt is present
    get_target_property(_qmake_exec Qt6::qmake IMPORTED_LOCATION)
    if(_qmake_exec)
        get_filename_component(_qt_bin_dir "${_qmake_exec}" DIRECTORY)
        find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")
        if(WINDEPLOYQT_EXECUTABLE)
            add_custom_command(TARGET ImagineStudio POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    --no-system-d3d-compiler
                    --no-opengl-sw
                    "$<TARGET_FILE:ImagineStudio>"
                COMMENT "Deploying Qt runtime dependencies..."
            )
        endif()
    endif()
endif()

enable_testing()
add_executable(ImagineTests
    tests/ImagineTests.cpp
)
target_link_libraries(ImagineTests PRIVATE
    imagine_core
    Qt6::Widgets
    Qt6::Test
)
add_test(NAME ImagineTests COMMAND ImagineTests)
