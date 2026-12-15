add_executable(metalidim-cli main.cpp)
target_link_libraries(metalidim-cli PRIVATE metalidim_engine)
set_target_properties(metalidim-cli PROPERTIES OUTPUT_NAME metalidim)
install(TARGETS metalidim-cli RUNTIME DESTINATION bin)
