cmake_minimum_required(VERSION 3.24)
project(MakRtiClient VERSION 0.2.0 LANGUAGES CXX)

option(MAKRTI_BUILD_TESTS "Build tests" ON)
option(MAKRTI_BUILD_CLI "Build the command-line application" ON)
option(MAKRTI_BUILD_SHARED "Build the shared C++ library" ON)
option(MAKRTI_BUILD_C_API "Build the stable C ABI shared library" ON)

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

set(MAKRTI_CORE_SOURCES
    src/client/client.cpp
    src/configuration/configuration.cpp
    src/encoding/encoding.cpp
    src/transport/mock_transport.cpp
    ${MAKRTI_GENERATED_SOURCES})

function(makrti_configure_core target)
    add_dependencies(${target} makrti_generate)
    target_include_directories(${target}
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
            "$<BUILD_INTERFACE:${MAKRTI_GENERATED_DIR}/include>"
            "$<INSTALL_INTERFACE:include>")
    target_compile_features(${target} PUBLIC cxx_std_17)
    set_target_properties(${target} PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN YES
        POSITION_INDEPENDENT_CODE ON)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(makrti_client_static STATIC ${MAKRTI_CORE_SOURCES})
makrti_configure_core(makrti_client_static)
target_compile_definitions(makrti_client_static PUBLIC MAKRTI_STATIC)
set_target_properties(makrti_client_static PROPERTIES
    EXPORT_NAME static
    OUTPUT_NAME "$<IF:$<PLATFORM_ID:Windows>,makrti_client_static,makrti_client>")
add_library(MakRtiClient::static ALIAS makrti_client_static)

if(MAKRTI_BUILD_SHARED)
    add_library(makrti_client_shared SHARED ${MAKRTI_CORE_SOURCES})
    makrti_configure_core(makrti_client_shared)
    target_compile_definitions(makrti_client_shared PRIVATE MAKRTI_BUILDING_LIBRARY)
    set_target_properties(makrti_client_shared PROPERTIES
        EXPORT_NAME shared
        OUTPUT_NAME makrti_client
        ARCHIVE_OUTPUT_NAME makrti_client_import
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR})
    add_library(MakRtiClient::shared ALIAS makrti_client_shared)
endif()

if(MAKRTI_BUILD_C_API)
    add_library(makrti_c SHARED src/c_api/makrti_c.cpp)
    target_link_libraries(makrti_c PRIVATE makrti_client_static)
    target_include_directories(makrti_c PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:include>")
    target_compile_features(makrti_c PRIVATE cxx_std_17)
    target_compile_definitions(makrti_c PRIVATE
        MAKRTI_C_BUILDING_LIBRARY
        MAKRTI_VERSION="${PROJECT_VERSION}")
    set_target_properties(makrti_c PROPERTIES
        EXPORT_NAME c
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN YES
        OUTPUT_NAME makrti_c)
    if(MSVC)
        target_compile_options(makrti_c PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(makrti_c PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_library(MakRtiClient::c ALIAS makrti_c)
endif()

if(TARGET makrti_client_shared AND MSVC)
    target_compile_options(makrti_client_shared PRIVATE /wd4251 /wd4275)
endif()

if(MAKRTI_BUILD_CLI)
    add_executable(makrti-cli apps/makrti-cli/main.cpp)
    target_link_libraries(makrti-cli PRIVATE makrti_client_static)
endif()

if(MAKRTI_BUILD_TESTS)
    enable_testing()
    add_executable(makrti_tests tests/unit/client_tests.cpp)
    target_link_libraries(makrti_tests PRIVATE makrti_client_static)
    target_compile_definitions(makrti_tests PRIVATE
        MAKRTI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME makrti_unit COMMAND makrti_tests)
    if(MAKRTI_BUILD_SHARED)
        add_executable(makrti_shared_tests tests/unit/client_tests.cpp)
        target_link_libraries(makrti_shared_tests PRIVATE makrti_client_shared)
        target_compile_definitions(makrti_shared_tests PRIVATE
            MAKRTI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME makrti_shared_api COMMAND makrti_shared_tests)
    endif()
    add_test(NAME makrti_contract
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate-fom.py"
                --fdd "${MAKRTI_FDD}" --bindings "${MAKRTI_BINDINGS}"
                --generated "${MAKRTI_GENERATED_DIR}")
    add_test(NAME makrti_generator_tests
        COMMAND "${Python3_EXECUTABLE}" -m unittest discover
                -s "${CMAKE_CURRENT_SOURCE_DIR}/tests/contract" -v)
    if(MAKRTI_BUILD_C_API)
        add_executable(makrti_c_tests tests/c_api/c_api_tests.cpp)
        target_link_libraries(makrti_c_tests PRIVATE makrti_c)
        target_compile_definitions(makrti_c_tests PRIVATE
            MAKRTI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME makrti_c_api COMMAND makrti_c_tests)
    endif()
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
set(MAKRTI_INSTALL_TARGETS makrti_client_static)
if(TARGET makrti_client_shared)
    list(APPEND MAKRTI_INSTALL_TARGETS makrti_client_shared)
endif()
if(TARGET makrti_c)
    list(APPEND MAKRTI_INSTALL_TARGETS makrti_c)
endif()
install(TARGETS ${MAKRTI_INSTALL_TARGETS} EXPORT MakRtiClientTargets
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
