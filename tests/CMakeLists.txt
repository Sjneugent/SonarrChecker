add_executable(tv_dupe_audit_tests
  test_core.cpp
  ../src/utils.cpp
)

target_include_directories(tv_dupe_audit_tests PRIVATE ../src)
target_link_libraries(tv_dupe_audit_tests PRIVATE Advapi32)

add_test(NAME tv_dupe_audit_tests COMMAND tv_dupe_audit_tests)


