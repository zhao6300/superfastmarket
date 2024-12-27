project(marketapi C CXX)

add_subdirectory(lib)
message("-- ENABLE_TEST: ${ENABLE_TEST}")
if (ENABLE_TEST)
message("-- Building tests")

include_directories(
    "lib/googlemock"
    "lib/googlemock/include"
    "lib/googletest"
    "lib/googletest/include"
)

set(SOURCES
../src/sdk2.cc 
../src/thread.cc 
../src/broadcast.cc
)

add_executable(sdk_test 
${SOURCES}
)

target_include_directories(sdk_test PUBLIC
${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(sdk_test 
pthread
gtest 
gtest_main
gmock
)


endif ()
