cmake_minimum_required(VERSION 3.24)
project(MakRtiClient VERSION 0.1.0 LANGUAGES CXX)

option(MAKRTI_BUILD_TESTS "Build tests" ON)
option(MAKRTI_BUILD_CLI "Build the command-line application" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(MAKRTI_FDD "${CMAKE_CURRENT_SOURCE_DIR}/definitions/fom/Simulation.xml")
set(MAKRTI_BINDINGS "${CMAKE_CURRENT_SOURCE_DIR}/definitions/bindings/client-bindings.xml")
set(MAKRTI_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/generated")
set(MAKRTI_GENERATED_HEADERS
    "${MAKRTI_GENERATED_DIR}/include/makrti/generated/messages.hpp"
    "${MAKRTI_GENERATED_DIR}/include/makrti/generated/bindings.hpp")
set(MAKRTI_GENERATED_SOURCES
    "${MAKRTI_GENERATED_DIR}/src/bindings.cpp")
set(MAKRTI_GENERATED_MANIFEST "${MAKRTI_GENERATED_DIR}/contract.sha256")

add_custom_command(
    OUTPUT ${MAKRTI_GENERATED_HEADERS} ${MAKRTI_GENERATED_SOURCES} ${MAKRTI_GENERATED_MANIFEST}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate-fom.py"
            --fdd "${MAKRTI_FDD}" --bindings "${MAKRTI_BINDINGS}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate-bindings.py"
            --fdd "${MAKRTI_FDD}" --bindings "${MAKRTI_BINDINGS}"
            --output "${MAKRTI_GENERATED_DIR}"
    DEPENDS "${MAKRTI_FDD}" "${MAKRTI_BINDINGS}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate-fom.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate-bindings.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/fom_model.py"
    COMMENT "Validating the IEEE 1516-2000 contract and generating C++ bindings"
    VERBATIM)

add_custom_target(makrti_generate DEPENDS
    ${MAKRTI_GENERATED_HEADERS} ${MAKRTI_GENERATED_SOURCES} ${MAKRTI_GENERATED_MANIFEST})

add_library(makrti_client
    src/client/client.cpp
    src/configuration/configuration.cpp
    src/encoding/encoding.cpp
    src/transport/mock_transport.cpp
    ${MAKRTI_GENERATED_SOURCES})
add_dependencies(makrti_client makrti_generate)

target_include_directories(makrti_client
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<BUILD_INTERFACE:${MAKRTI_GENERATED_DIR}/include>"
        "$<INSTALL_INTERFACE:include>")
target_compile_features(makrti_client PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(makrti_client PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(makrti_client PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MAKRTI_BUILD_CLI)
    add_executable(makrti-cli apps/makrti-cli/main.cpp)
    target_link_libraries(makrti-cli PRIVATE makrti_client)
endif()

if(MAKRTI_BUILD_TESTS)
    enable_testing()
    add_executable(makrti_tests tests/unit/client_tests.cpp)
    target_link_libraries(makrti_tests PRIVATE makrti_client)
    target_compile_definitions(makrti_tests PRIVATE
        MAKRTI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME makrti_unit COMMAND makrti_tests)
    add_test(NAME makrti_contract
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate-fom.py"
                --fdd "${MAKRTI_FDD}" --bindings "${MAKRTI_BINDINGS}"
                --generated "${MAKRTI_GENERATED_DIR}")
    add_test(NAME makrti_generator_tests
        COMMAND "${Python3_EXECUTABLE}" -m unittest discover
                -s "${CMAKE_CURRENT_SOURCE_DIR}/tests/contract" -v)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/MakRtiClientConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/MakRtiClientConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MakRtiClient")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/MakRtiClientConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion)
install(TARGETS makrti_client EXPORT MakRtiClientTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/makrti DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY generated/include/makrti DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY definitions/ DESTINATION ${CMAKE_INSTALL_DATADIR}/makrti/definitions)
install(DIRECTORY config/ DESTINATION ${CMAKE_INSTALL_DATADIR}/makrti/config)
install(EXPORT MakRtiClientTargets
    FILE MakRtiClientTargets.cmake
    NAMESPACE MakRtiClient::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/MakRtiClient)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/MakRtiClientConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/MakRtiClientConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/MakRtiClient)
