add_executable(titan_render render.cpp)
target_link_libraries(titan_render PRIVATE titan::core)

add_executable(titan_benchmark benchmark.cpp)
target_link_libraries(titan_benchmark PRIVATE titan::core)
