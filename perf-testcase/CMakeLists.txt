cmake_minimum_required(VERSION 3.10)
project(systemc_pipeline_perf CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O2")

find_package(SystemCLanguage CONFIG REQUIRED)

add_executable(pipeline_perf main.cpp)
target_link_libraries(pipeline_perf SystemC::systemc)

add_executable(multi_chain_perf multi_chain_main.cpp)
target_link_libraries(multi_chain_perf SystemC::systemc)

add_executable(parallel_perf parallel_main.cpp)
target_link_libraries(parallel_perf SystemC::systemc)

add_executable(nested_perf nested_main.cpp)
target_link_libraries(nested_perf SystemC::systemc)

add_executable(heavy_parallel_perf heavy_parallel_main.cpp)
target_link_libraries(heavy_parallel_perf SystemC::systemc)

add_executable(verify_mt verify_main.cpp)
target_link_libraries(verify_mt SystemC::systemc)
