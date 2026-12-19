function(add_module_bench name src)
  add_executable(${name} ${src})
  target_link_libraries(${name} PRIVATE fixcast_headers benchmark::benchmark_main)
  target_compile_options(${name} PRIVATE -O3 -march=native)
endfunction()

add_module_bench(bench_spsc bench_spsc.cpp)
add_module_bench(bench_multicast bench_multicast.cpp)
