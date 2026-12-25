cmake_minimum_required(VERSION 3.16)
project(pi_telemetry C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
add_compile_options(-Wall -Wextra)

set(MICROROS_DIR "" CACHE PATH "Folder with libmicroros.a and include/")

add_library(metrics STATIC src/metrics.c)
target_include_directories(metrics PUBLIC src)

if(MICROROS_DIR)
  add_executable(pi_telemetry src/main.c)
  target_include_directories(pi_telemetry SYSTEM PRIVATE ${MICROROS_DIR}/include)
  target_link_libraries(pi_telemetry PRIVATE metrics ${MICROROS_DIR}/libmicroros.a m)
endif()

enable_testing()
add_executable(test_metrics test/test_metrics.c)
target_link_libraries(test_metrics PRIVATE metrics)
add_test(NAME metrics COMMAND test_metrics)
