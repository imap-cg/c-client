add_executable(read_local_mailbox read_local_mailbox.c)
target_include_directories(read_local_mailbox PRIVATE
  "${CMAKE_BINARY_DIR}/generated"
  "${PROJECT_SOURCE_DIR}/src/c-client"
  "${PROJECT_SOURCE_DIR}/src/osdep/unix")
target_link_libraries(read_local_mailbox PRIVATE c-client)

add_test(NAME read_local_mailbox
  COMMAND read_local_mailbox "${CMAKE_CURRENT_SOURCE_DIR}/two_messages.mbox")
