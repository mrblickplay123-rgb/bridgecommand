
add_executable(bridgecommand-ed
    main.cpp
    ControllerModel.cpp
    EventReceiver.cpp
    ImportExportGUI.cpp
    GUI.cpp
    StartupEventReceiver.cpp
)

target_link_libraries(bridgecommand-ed
    bc_common
)
