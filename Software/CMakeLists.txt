cmake_minimum_required(VERSION 3.10)

project(PRJK3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

set(SOFTWARE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(SRC_DIR "${SOFTWARE_ROOT}/src")
set(EXTERNAL_DIR "${SRC_DIR}/backend/external")

# The bundled dependencies are header-only except for llhttp.
add_library(asio INTERFACE)
add_library(asio::asio ALIAS asio)
target_include_directories(asio INTERFACE "${EXTERNAL_DIR}/asio")

add_library(fmt INTERFACE)
add_library(fmt::fmt ALIAS fmt)
target_include_directories(fmt INTERFACE "${EXTERNAL_DIR}/fmt")
target_compile_definitions(fmt INTERFACE FMT_HEADER_ONLY=1)

add_library(expected-lite INTERFACE)
add_library(expected-lite::expected-lite ALIAS expected-lite)
target_include_directories(expected-lite INTERFACE "${EXTERNAL_DIR}/expected-lite")

add_library(llhttp STATIC
    "${EXTERNAL_DIR}/llhttp/api.c"
    "${EXTERNAL_DIR}/llhttp/http.c"
    "${EXTERNAL_DIR}/llhttp/llhttp.c"
)
add_library(llhttp::llhttp ALIAS llhttp)
target_include_directories(llhttp PUBLIC "${EXTERNAL_DIR}/llhttp")

# Configure the bundled RESTinio CMake target to use the bundled dependencies.
set(RESTINIO_ASIO_SOURCE "standalone")
set(RESTINIO_DEP_STANDALONE_ASIO "bundled")
set(RESTINIO_DEP_LLHTTP "bundled")
set(RESTINIO_DEP_FMT "bundled")
set(RESTINIO_DEP_EXPECTED_LITE "bundled")
set(RESTINIO_EXPLICIT_CPPSTD "20")
add_subdirectory("${EXTERNAL_DIR}/restinio" "${CMAKE_CURRENT_BINARY_DIR}/restinio")

# HTTP backend and browser interface.
add_executable(PRJK3
    "${SRC_DIR}/backend/src/main.cpp"
    "${SRC_DIR}/backend/src/Backend.cpp"
    "${SRC_DIR}/domain/Rute/D_rute.cpp"
)
target_include_directories(PRJK3 PRIVATE
    "${SRC_DIR}/backend/src"
    "${SRC_DIR}/domain/Queue"
    "${SRC_DIR}/domain/Rute"
)
target_link_libraries(PRJK3 PRIVATE
    restinio::restinio
    Threads::Threads
)

# Standalone UART controller application. The checked-in UART header has a
# suffix in its filename, while the sources include it as IF_raspberry.h;
# copy it to a generated include directory under the expected include name.
set(UART_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/uart")
file(MAKE_DIRECTORY "${UART_GENERATED_DIR}")
configure_file(
    "${SRC_DIR}/uart/IF_raspberry (1).h"
    "${UART_GENERATED_DIR}/IF_raspberry.h"
    COPYONLY
)

add_executable(uart_controller
    "${SRC_DIR}/main.cpp"
    "${SRC_DIR}/uart/IF_raspberry (1).cpp"
)
target_include_directories(uart_controller PRIVATE
    "${UART_GENERATED_DIR}"
    "${SRC_DIR}/uart"
)

# The web directory contains static assets and does not need compilation.
