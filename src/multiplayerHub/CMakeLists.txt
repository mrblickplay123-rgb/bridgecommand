
add_executable(bridgecommand-mh
    main.cpp
    LinesData.cpp
    Network.cpp
    ScenarioChoice.cpp
    ShipPositions.cpp
    StartupEventReceiver.cpp
    EventReceiver.cpp
)

if (WIN32)
target_link_libraries(bridgecommand-mh
    bc_common
    enet64
    winmm
    ws2_32
)
else ()
target_link_libraries(bridgecommand-mh
    bc_common
    enet
)
endif ()

