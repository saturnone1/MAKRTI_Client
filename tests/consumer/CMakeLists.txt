cmake_minimum_required(VERSION 3.24)
project(MakRtiClientConsumer LANGUAGES CXX)

find_package(MakRtiClient CONFIG REQUIRED)
add_executable(makrti_consumer main.cpp)
target_link_libraries(makrti_consumer PRIVATE MakRtiClient::makrti_client)
target_compile_features(makrti_consumer PRIVATE cxx_std_17)
