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

if(USE_OPENSSL)
  add_executable(check_certificate_names check_certificate_names.c)
  target_include_directories(check_certificate_names PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    "${PROJECT_SOURCE_DIR}/src/c-client"
    "${PROJECT_SOURCE_DIR}/src/osdep/unix")
  target_link_libraries(check_certificate_names PRIVATE
    c-client OpenSSL::SSL OpenSSL::Crypto)

  add_test(NAME check_certificate_names COMMAND check_certificate_names)
  set_tests_properties(check_certificate_names PROPERTIES TIMEOUT 60)
endif()
