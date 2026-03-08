cmake_minimum_required(VERSION 3.16)
project(shitcheck VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(
  shitcheck_lib
  src/config.cpp
  src/language_detector.cpp
  src/file_scanner.cpp
  src/external_linter.cpp
  src/rule_engine.cpp
  src/score_engine.cpp
  src/reporter.cpp
)

target_include_directories(shitcheck_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(shitcheck src/main.cpp)
target_link_libraries(shitcheck PRIVATE shitcheck_lib)

enable_testing()
add_executable(shitcheck_tests tests/test_main.cpp)
target_link_libraries(shitcheck_tests PRIVATE shitcheck_lib)
add_test(NAME shitcheck_tests COMMAND shitcheck_tests)

if(MSVC)
  target_compile_options(shitcheck_lib PRIVATE /utf-8)
  target_compile_options(shitcheck PRIVATE /utf-8)
  target_compile_options(shitcheck_tests PRIVATE /utf-8)
endif()

install(TARGETS shitcheck RUNTIME DESTINATION .)
install(FILES README.md .shitcheck.yml.example run_shitcheck.bat DESTINATION .)
