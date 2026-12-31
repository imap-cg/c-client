foreach(test IN ITEMS read_local_mailbox read_local_mailbox_without_mm_login_method)
  add_executable(${test} read_local_mailbox.c)
  target_include_directories(${test} PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    "${PROJECT_SOURCE_DIR}/src/c-client"
    "${PROJECT_SOURCE_DIR}/src/osdep/unix")
  target_link_libraries(${test} PRIVATE c-client)

  add_test(NAME ${test}
    COMMAND ${test} "${CMAKE_CURRENT_SOURCE_DIR}/two_messages.mbox")
endforeach()

target_compile_definitions(read_local_mailbox_without_mm_login_method PRIVATE
  WITHOUT_MM_LOGIN_METHOD)

add_executable(many_open_files many_open_files.c)
target_include_directories(many_open_files PRIVATE
  "${CMAKE_BINARY_DIR}/generated"
  "${PROJECT_SOURCE_DIR}/src/c-client"
  "${PROJECT_SOURCE_DIR}/src/osdep/unix")
target_link_libraries(many_open_files PRIVATE c-client)
if(USE_OPENSSL)
  target_compile_definitions(many_open_files PRIVATE WITH_TLS)
  target_link_libraries(many_open_files PRIVATE OpenSSL::SSL OpenSSL::Crypto)
endif()
add_test(NAME many_open_files COMMAND many_open_files)
set_tests_properties(many_open_files PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
