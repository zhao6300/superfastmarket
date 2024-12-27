cmake_minimum_required(VERSION 3.5.1)
project(marketapi C CXX)

if (POLICY CMP0069)
  cmake_policy(SET CMP0069 NEW)
endif (POLICY CMP0069)

if (POLICY CMP0077)
  cmake_policy(SET CMP0077 NEW)
endif (POLICY CMP0077)

set(CMAKE_CXX_STANDARD 17)

set(CMAKE_CXX_FLAGS "-O1  ")
set(CMAKE_CXX_FLAGS_DEBUG "-g -Wall -Wextra")

include_directories("${CMAKE_CURRENT_BINARY_DIR}/src")
include_directories("${CMAKE_CURRENT_BINARY_DIR}")
include_directories("${CMAKE_CURRENT_BINARY_DIR}/lib")


add_custom_target(
    build_driver
    COMMAND make bin -C ${CMAKE_SOURCE_DIR}/src/lib/exanic-2.7.1
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/
    COMMENT "Building using Makefile"
)


configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/src/version.h.in.cmake
  ${CMAKE_CURRENT_SOURCE_DIR}/src/include/version.h
  @ONLY
)

set(LIBRARY_NAME marketapi_lib)

option(WITH_LTTNG "LTTng tracing is enabled" OFF)
if(${WITH_LTTNG} ON)
  find_package(LTTngUST REQUIRED)
  find_program(LTTNG_GEN_TP
    lttng-gen-tp)
  if(NOT LTTNG_GEN_TP)
    message(FATAL_ERROR "Can't find lttng-gen-tp.")
  endif()
endif(${WITH_LTTNG})

set(LIB_SRCS 
  src/sdk2.cc 
  src/thread.cc 
  src/multicast.cc
  src/config.cc
)

set(OBJLIB objlib)

add_library(${OBJLIB} OBJECT ${LIB_SRCS})
set_property(TARGET objlib PROPERTY POSITION_INDEPENDENT_CODE 1)

target_link_libraries(${OBJLIB}
  pthread 
  ${LIBRARY_NAME}
)



add_library(${LIBRARY_NAME} SHARED  $<TARGET_OBJECTS:${OBJLIB}>)
set_target_properties(${LIBRARY_NAME} PROPERTIES
  VERSION 1.0
  SOVERSION 1
  PUBLIC_HEADER "src/sdk2.h"
)

add_library(${LIBRARY_NAME} STATIC  $<TARGET_OBJECTS:${OBJLIB}>)



add_executable(marketapi
  src/main.cc
)

set_target_properties(marketapi PROPERTIES
  INSTALL_RPATH "."             # Set rpath to the current directory
  BUILD_WITH_INSTALL_RPATH TRUE # Ensure rpath is used at build time as well
)

target_link_libraries(marketapi
  pthread 
  ${LIBRARY_NAME}
)

add_subdirectory(test)