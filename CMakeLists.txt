cmake_minimum_required(VERSION 3.16)
project(tv_dupe_audit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TV_DUPE_AUDIT_BUILD_TESTS "Build unit tests" ON)

add_executable(tv_dupe_audit
  src/main.cpp
  src/cli.cpp
  src/utils.cpp
  src/discovery.cpp
  src/scanner.cpp
  src/matcher.cpp
  src/reporting.cpp
)

target_include_directories(tv_dupe_audit PRIVATE src)
target_link_libraries(tv_dupe_audit PRIVATE Advapi32)

if (MSVC)
  target_compile_options(tv_dupe_audit PRIVATE /W4 /permissive-)
else()
  target_compile_options(tv_dupe_audit PRIVATE -Wall -Wextra -Wpedantic)
endif()

if (TV_DUPE_AUDIT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()