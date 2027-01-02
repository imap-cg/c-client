function(add_c_client_test name source)
  add_executable(${name} ${source})
  target_include_directories(${name} PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    "${PROJECT_SOURCE_DIR}/src/c-client"
    "${PROJECT_SOURCE_DIR}/src/osdep/unix")
  target_link_libraries(${name} PRIVATE c-client)
  add_test(NAME ${name} COMMAND ${name} ${ARGN})
endfunction()

set(mailbox "${CMAKE_CURRENT_SOURCE_DIR}/two_messages.mbox")
add_c_client_test(read_local_mailbox read_local_mailbox.c "${mailbox}")
add_c_client_test(read_local_mailbox_without_mm_login_method
  read_local_mailbox.c "${mailbox}")
target_compile_definitions(read_local_mailbox_without_mm_login_method PRIVATE
  WITHOUT_MM_LOGIN_METHOD)
add_c_client_test(password_login password_login.c)
add_c_client_test(fetch_body_long_section fetch_body_long_section.c "${mailbox}")
add_c_client_test(graph_attachment_types graph_attachment_types.c)

add_c_client_test(many_open_files many_open_files.c)
if(USE_OPENSSL)
  target_compile_definitions(many_open_files PRIVATE WITH_TLS)
  target_link_libraries(many_open_files PRIVATE OpenSSL::SSL OpenSSL::Crypto)
endif()
set_tests_properties(many_open_files PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

if(USE_OPENSSL)
  add_c_client_test(check_certificate_names check_certificate_names.c)
  target_link_libraries(check_certificate_names PRIVATE
    OpenSSL::SSL OpenSSL::Crypto)
  set_tests_properties(check_certificate_names PROPERTIES TIMEOUT 60)
endif()
