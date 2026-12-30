cmake_minimum_required(VERSION 3.20)
project(j1939_cpp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(J1939_BUILD_TESTS "Build unit tests" ON)
option(J1939_BUILD_EXAMPLES "Build examples (Linux only)" ON)
option(J1939_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(J1939_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# Core library: portable, no OS dependencies, no heap allocation.
add_library(j1939 src/address_claim.cpp src/transport.cpp)
add_library(j1939::j1939 ALIAS j1939)
target_include_directories(j1939 PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
target_compile_options(j1939 PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror>)

# Linux SocketCAN backend.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_library(j1939_socketcan src/socketcan.cpp)
  add_library(j1939::socketcan ALIAS j1939_socketcan)
  target_link_libraries(j1939_socketcan PUBLIC j1939)

  if(J1939_BUILD_EXAMPLES)
    add_executable(j1939dump examples/j1939dump.cpp)
    target_link_libraries(j1939dump PRIVATE j1939_socketcan)
  endif()
endif()

if(J1939_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

install(TARGETS j1939 EXPORT j1939Targets)
install(DIRECTORY include/ DESTINATION include)
