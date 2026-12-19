include(GoogleTest)

function(add_module_test name src)
  add_executable(${name} ${src})
  target_link_libraries(${name} PRIVATE fixcast_headers GTest::gtest_main)
  gtest_discover_tests(${name})
endfunction()

add_module_test(test_spsc test_spsc.cpp)
add_module_test(test_multicast_comm test_multicast_comm.cpp)