cmake_minimum_required(VERSION 3.8)
project(bridgecommand)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif ()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if (APPLE)
    if (NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}" CACHE STRING "Target macOS architectures")
    endif ()
    if (NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        if (CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
            set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target")
        else ()
            set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS deployment target")
        endif ()
    endif ()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libc++")
endif (APPLE)

if (WIN32)
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MT")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MTd")

add_subdirectory(libs/asio)
add_subdirectory(libs/serial)
set(BUILD_LOADER ON CACHE BOOL "Build OpenXR loader" FORCE)
set(DYNAMIC_LOADER OFF CACHE BOOL "Build OpenXR loader as a static library" FORCE)
set(BUILD_API_LAYERS OFF CACHE BOOL "Disable OpenXR API layers" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "Disable OpenXR tests" FORCE)
set(BUILD_CONFORMANCE_TESTS OFF CACHE BOOL "Disable OpenXR conformance tests" FORCE)
set(BUILD_WITH_SYSTEM_JSONCPP OFF CACHE BOOL "Use bundled jsoncpp for OpenXR" FORCE)
set(BUILD_FORCE_GENERATION OFF CACHE BOOL "Use pre-generated OpenXR loader sources" FORCE)
add_subdirectory(libs/OpenXR/OpenXR-SDK-main EXCLUDE_FROM_ALL)
if (MSVC AND TARGET openxr_loader)
    set_target_properties(openxr_loader PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif ()
include_directories("libs/enet-1.3.14/include")
include_directories(libs/libsndfile/include)
include_directories(libs/portaudio/include)
include_directories(libs/Irrlicht/irrlicht-svn/include)

LINK_DIRECTORIES(libs/libsndfile/lib)
LINK_DIRECTORIES(libs/portaudio/lib)
LINK_DIRECTORIES(libs/enet-1.3.14)
LINK_DIRECTORIES(libs/Irrlicht/irrlicht-svn/lib/Win64-visualstudio)
else (WIN32)
add_subdirectory(libs/asio)
add_subdirectory(libs/enet-1.3.14)
add_subdirectory(libs/Irrlicht)
add_subdirectory(libs/serial)

include_directories("libs/enet-1.3.14/include")
endif (WIN32)

add_definitions(-DWITH_SOUND)
# add_definitions(-DWITH_PROFILING)
if (NOT APPLE)
    #add_definitions(-DFOR_DEB)
endif (NOT APPLE)

option(BC_ENABLE_WARNINGS "Enable baseline compiler warnings" OFF)
option(BC_ENABLE_SANITIZERS "Enable ASan/UBSan on GCC/Clang" OFF)
option(BUILD_TESTING "Build unit tests" ON)

if (BC_ENABLE_WARNINGS)
    if (MSVC)
        add_compile_options(/W3)
    else ()
        add_compile_options(-Wall -Wextra)
    endif ()
endif ()

if (BC_ENABLE_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif ()

# Shared common library used by simulator and companion tools
set(BC_COMMON_SOURCES
    Angles.cpp
    IniFile.cpp
    Lang.cpp
    ScenarioDataStructure.cpp
    Utilities.cpp
)

add_library(bc_common STATIC ${BC_COMMON_SOURCES})
target_include_directories(bc_common PUBLIC ${CMAKE_SOURCE_DIR})
if (WIN32)
    target_link_libraries(bc_common PUBLIC irrlicht)
else ()
    target_link_libraries(bc_common PUBLIC bc-irrlicht)
endif ()

# optional tools
add_subdirectory(controller)
add_subdirectory(editor)
add_subdirectory(iniEditor)
add_subdirectory(launcher)
add_subdirectory(multiplayerHub)
add_subdirectory(repeater)

set(CMAKE_THREAD_PREFER_PTHREAD ON)
find_package(Threads REQUIRED)
if (NOT APPLE AND NOT WIN32)
find_package(OpenXR REQUIRED)
endif(NOT APPLE AND NOT WIN32)

set(BC_CORE_SOURCES
    iprof.cpp
    AIS.cpp
    Application.cpp
    Autopilot.cpp
    AzimuthDial.cpp
    Buoy.cpp
    Buoys.cpp
    Camera.cpp
    ControlVisualiser.cpp
    DefaultEventReceiver.cpp
    FFTWave.cpp
    GUIMain.cpp
    GUIRectangle.cpp
    HeadingIndicator.cpp
    LandLights.cpp
    LandObject.cpp
    LandObjects.cpp
    Light.cpp
    Line.cpp
    Lines.cpp
    ManOverboard.cpp
    MovingWater.cpp
    MyEventReceiver.cpp
    NMEA.cpp
    NavLight.cpp
    Network.cpp
    NetworkPrimary.cpp
    NetworkSecondary.cpp
    NumberToImage.cpp
    OtherShip.cpp
    OtherShips.cpp
    OutlineScrollBar.cpp
    OwnShip.cpp
    RadarCalculation.cpp
    RadarScreen.cpp
    Rain.cpp
    RainField.cpp
    RainModel.cpp
    ScenarioChoice.cpp
    ScrollDial.cpp
    Ship.cpp
    SimulationModel.cpp
    Sky.cpp
    Sound.cpp
    StartupEventReceiver.cpp
    Terrain.cpp
    TerrainShader.cpp
    Tide.cpp
    VRInterface.cpp
    ExitMessage.cpp
    Water.cpp
    BCTerrainSceneNode.cpp
    BCTerrainTriangleSelector.cpp
)

add_library(bc_core STATIC ${BC_CORE_SOURCES})
target_include_directories(bc_core PUBLIC ${CMAKE_SOURCE_DIR})

add_executable(bridgecommand-bc
    main.cpp
)

if (APPLE)
    
    add_library(sndfile STATIC IMPORTED) # or STATIC instead of SHARED
    set_target_properties(sndfile PROPERTIES
      IMPORTED_LOCATION "${CMAKE_SOURCE_DIR}/libs/libsndfile/lib/libsndfile.a"
      INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/libs/libsndfile/include"
    )
    add_library(portaudio STATIC IMPORTED) # or STATIC instead of SHARED
    set_target_properties(portaudio PROPERTIES
      IMPORTED_LOCATION "${CMAKE_SOURCE_DIR}/libs/portaudio/lib/libportaudio.a"
      INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/libs/portaudio/include"
    )

    target_link_libraries(bc_core PUBLIC
        bc_common
        bc-asio
        enet
        bc-serial
        Threads::Threads
        sndfile
        portaudio
        "-framework AudioUnit"
        "-framework AudioToolbox"
        "-framework CoreAudio"
        "-framework CoreFoundation"
        "-framework CoreServices"
    )
elseif (WIN32)
    target_link_libraries(bc_core PUBLIC
        bc_common
        bc-asio
        enet64
        bc-serial
        Threads::Threads
        sndfile
        portaudio_x64
        winmm
        ws2_32
        openxr_loader
        opengl32
    )
else ()
    target_link_libraries(bc_core PUBLIC
        bc_common
        bc-asio
        enet
        bc-serial
        Threads::Threads
        sndfile
        portaudio
        asound
        GL
        OpenXR::openxr_loader
    )
endif ()

target_link_libraries(bridgecommand-bc PRIVATE bc_core)

if (BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif ()
