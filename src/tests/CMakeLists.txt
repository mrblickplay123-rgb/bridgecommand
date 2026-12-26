add_executable(test_angles test_angles.cpp)
target_link_libraries(test_angles PRIVATE bc_common)
add_test(NAME test_angles COMMAND test_angles)

add_executable(test_ini test_ini.cpp)
target_link_libraries(test_ini PRIVATE bc_common)
add_test(NAME test_ini COMMAND test_ini)

add_executable(test_scenario test_scenario.cpp)
target_link_libraries(test_scenario PRIVATE bc_common)
add_test(NAME test_scenario COMMAND test_scenario)

add_executable(test_radar_geometry test_radar_geometry.cpp)
target_link_libraries(test_radar_geometry PRIVATE bc_common)
add_test(NAME test_radar_geometry COMMAND test_radar_geometry)

add_executable(test_tide test_tide.cpp ../Tide.cpp)
target_link_libraries(test_tide PRIVATE bc_common)
add_test(NAME test_tide COMMAND test_tide)

add_executable(test_stage3_golden test_stage3_golden.cpp ../Application.cpp)
target_link_libraries(test_stage3_golden PRIVATE bc_common)
add_test(NAME test_stage3_golden COMMAND test_stage3_golden)

add_executable(test_rain_model test_rain_model.cpp ../RainModel.cpp)
target_link_libraries(test_rain_model PRIVATE bc_common)
add_test(NAME test_rain_model COMMAND test_rain_model)

add_executable(test_rain_field test_rain_field.cpp ../RainField.cpp ../RainModel.cpp)
target_link_libraries(test_rain_field PRIVATE bc_common)
add_test(NAME test_rain_field COMMAND test_rain_field)
