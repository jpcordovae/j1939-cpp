include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(j1939_tests
  test_can_id.cpp
  test_name.cpp
  test_spn.cpp
  test_address_claim.cpp
  test_transport.cpp)
target_link_libraries(j1939_tests PRIVATE j1939 GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(j1939_tests)

# Optional integration test over a virtual CAN interface (set J1939_VCAN=vcan0).
if(TARGET j1939_socketcan)
  add_executable(j1939_vcan_test test_vcan.cpp)
  target_link_libraries(j1939_vcan_test PRIVATE j1939_socketcan GTest::gtest_main)
  gtest_discover_tests(j1939_vcan_test)
endif()
