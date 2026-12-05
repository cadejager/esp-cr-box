cmake_minimum_required(VERSION 3.16)
project(cr_fans_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Werror)

enable_testing()

set(COMPONENT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../components/cr_fans)
file(GLOB LOGIC_SOURCES ${COMPONENT_DIR}/fan_*.cpp)
file(GLOB TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp)

foreach(test_src ${TEST_SOURCES})
  get_filename_component(test_name ${test_src} NAME_WE)
  add_executable(${test_name} ${test_src} ${LOGIC_SOURCES})
  target_include_directories(${test_name} PRIVATE ${COMPONENT_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
