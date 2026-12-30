cmake_minimum_required(VERSION 3.16)

project(c-client
  VERSION 2027.0
  DESCRIPTION "IMAP, POP3 and NNTP client library"
  HOMEPAGE_URL "https://github.com/imap-cg/c-client"
  LANGUAGES C)

set(C_CLIENT_SOVERSION 2027)

include(GNUInstallDirs)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR
    "This build only supports Linux so far. Use the makefiles on ${CMAKE_SYSTEM_NAME}, see docs/BUILD.")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Type of build" FORCE)
endif()

option(BUILD_SHARED_LIBS "Build a shared library instead of a static one" ON)
option(USE_OPENSSL "Support TLS through OpenSSL" ON)
option(USE_KERBEROS "Support Kerberos logins through MIT Kerberos" ON)

set(MAIL_SPOOL_DIR "/var/mail" CACHE STRING "Folder with the system mailboxes")
set(NEWS_SPOOL_DIR "/var/spool/news" CACHE STRING "Folder with the news articles")
set(NEWS_ACTIVE_FILE "/var/lib/news/active" CACHE STRING "List of active newsgroups")
set(SSL_CERT_DIR "/etc/ssl/certs" CACHE STRING "Folder with the server certificates")
set(SSL_KEY_DIR "/etc/ssl/private" CACHE STRING "Folder with the server keys")

# The order matters, see src/osdep/unix/Makefile.
set(drivers
  mbox graph graphloser imap nntp pop3 mix mx mbx tenex mtx mh mmdf unix news
  phile dummy)
set(authenticators ext md5 pla log bea oa2)
if(USE_KERBEROS)
  list(PREPEND authenticators gss)
endif()

set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")

set(linkage_h "")
set(linkage_c "")
set(auths_c "")
foreach(driver IN LISTS drivers)
  string(APPEND linkage_h "extern DRIVER ${driver}driver;\n")
  string(APPEND linkage_c "  mail_link (&${driver}driver);\n")
endforeach()
if(USE_KERBEROS)
  string(APPEND auths_c "#include \"kerb_mit.c\"\n")
endif()
foreach(authenticator IN LISTS authenticators)
  string(APPEND linkage_h "extern AUTHENTICATOR auth_${authenticator};\n")
  string(APPEND linkage_c "  auth_link (&auth_${authenticator});\n")
  string(APPEND auths_c "#include \"auth_${authenticator}.c\"\n")
endforeach()
string(APPEND linkage_c "  mail_versioncheck (CCLIENTVERSION);\n")
if(USE_OPENSSL)
  string(APPEND linkage_h "int pith_ssl_encryption_version (char *);\n")
  string(APPEND linkage_c "  ssl_onceonlyinit ();\n")
  set(ssl_source ssl_unix.c)
else()
  set(ssl_source ssl_none.c)
endif()

file(GENERATE OUTPUT "${generated_dir}/linkage.h" CONTENT "${linkage_h}")
file(GENERATE OUTPUT "${generated_dir}/linkage.c" CONTENT "${linkage_c}")
file(GENERATE OUTPUT "${generated_dir}/auths.c" CONTENT "${auths_c}")
file(GENERATE OUTPUT "${generated_dir}/crexcl.c" CONTENT "#include \"crx_nfs.c\"\n")
file(GENERATE OUTPUT "${generated_dir}/ip_unix.c" CONTENT "#include \"ip6_unix.c\"\n")
configure_file(src/osdep/unix/os_slx.h "${generated_dir}/osdep.h" COPYONLY)

file(GENERATE OUTPUT "${generated_dir}/osdep.c" CONTENT
"#include \"os_slx.c\"
#include \"ckp_nul.c\"
#include \"log_std.c\"
#include \"${ssl_source}\"
")
set_source_files_properties("${generated_dir}/osdep.c" PROPERTIES GENERATED TRUE)

add_library(c-client
  "${generated_dir}/osdep.c"
  src/c-client/flstring.c
  src/c-client/graph.c
  src/c-client/http.c
  src/c-client/imap4r1.c
  src/c-client/json.c
  src/c-client/mail.c
  src/c-client/misc.c
  src/c-client/netmsg.c
  src/c-client/newsrc.c
  src/c-client/nntp.c
  src/c-client/pop3.c
  src/c-client/rfc822.c
  src/c-client/sha.c
  src/c-client/smanager.c
  src/c-client/smtp.c
  src/c-client/utf8.c
  src/c-client/utf8aux.c
  src/osdep/unix/dummy.c
  src/osdep/unix/fdstring.c
  src/osdep/unix/mbx.c
  src/osdep/unix/mh.c
  src/osdep/unix/mix.c
  src/osdep/unix/mmdf.c
  src/osdep/unix/mtx.c
  src/osdep/unix/mx.c
  src/osdep/unix/news.c
  src/osdep/unix/phile.c
  src/osdep/unix/pseudo.c
  src/osdep/unix/sig_psx.c
  src/osdep/unix/tenex.c
  src/osdep/unix/unix.c)

set_target_properties(c-client PROPERTIES
  C_STANDARD 99
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS ON
  POSITION_INDEPENDENT_CODE ON
  VERSION ${PROJECT_VERSION}
  SOVERSION ${C_CLIENT_SOVERSION})

target_include_directories(c-client PRIVATE
  "${generated_dir}"
  src/c-client
  src/osdep/unix
  src/charset)

# Do not define RSHPATH: opening a mailbox could then run rsh (CVE-2018-19518).
target_compile_definitions(c-client PRIVATE
  CHUNKSIZE=65536
  CREATEPROTO=unixproto
  EMPTYPROTO=unixproto
  MD5ENABLE="/etc/cram-md5.pwd"
  MAILSPOOL="${MAIL_SPOOL_DIR}"
  ANONYMOUSHOME="${MAIL_SPOOL_DIR}/anonymous"
  ACTIVEFILE="${NEWS_ACTIVE_FILE}"
  NEWSSPOOL="${NEWS_SPOOL_DIR}"
  LOCKPGM=""
  LOCKPGM1="/usr/libexec/mlock"
  LOCKPGM2="/usr/sbin/mlock"
  LOCKPGM3="/etc/mlock"
  LOCKPGM4="/usr/bin/mlock")

target_compile_options(c-client PRIVATE -fno-strict-aliasing -Wno-pointer-sign)

set(pc_requires_private "")

if(USE_OPENSSL)
  find_package(OpenSSL 1.1.1 REQUIRED)
  if(OPENSSL_VERSION VERSION_LESS 3)
    target_compile_definitions(c-client PRIVATE OPENSSL_1_1_0)
  else()
    target_compile_definitions(c-client PRIVATE OPENSSL_3_0)
  endif()
  target_compile_definitions(c-client PRIVATE
    SSL_CERT_DIRECTORY="${SSL_CERT_DIR}"
    SSL_KEY_DIRECTORY="${SSL_KEY_DIR}")
  target_include_directories(c-client PRIVATE "${OPENSSL_INCLUDE_DIR}/openssl")
  target_link_libraries(c-client PRIVATE OpenSSL::SSL OpenSSL::Crypto)
  list(APPEND pc_requires_private libssl libcrypto)
endif()

if(USE_KERBEROS)
  find_package(PkgConfig REQUIRED)
  pkg_search_module(GSSAPI REQUIRED IMPORTED_TARGET krb5-gssapi mit-krb5-gssapi)
  pkg_search_module(KRB5 REQUIRED IMPORTED_TARGET krb5 mit-krb5)
  target_compile_definitions(c-client PRIVATE
    GSS_C_NT_HOSTBASED_SERVICE=gss_nt_service_name
    KRB5_DEPRECATED=1)
  target_link_libraries(c-client PRIVATE PkgConfig::GSSAPI PkgConfig::KRB5)
  list(APPEND pc_requires_private ${GSSAPI_MODULE_NAME} ${KRB5_MODULE_NAME})
endif()

set(header_dir "${CMAKE_INSTALL_INCLUDEDIR}/c-client")

file(GLOB public_headers src/c-client/*.h)
list(REMOVE_ITEM public_headers
  "${CMAKE_CURRENT_SOURCE_DIR}/src/c-client/sha-private.h")

install(TARGETS c-client
  LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES
  ${public_headers}
  src/osdep/unix/dummy.h
  src/osdep/unix/env_unix.h
  src/osdep/unix/fdstring.h
  src/osdep/unix/pseudo.h
  src/osdep/unix/tcp_unix.h
  src/osdep/unix/unix.h
  "${generated_dir}/linkage.c"
  "${generated_dir}/linkage.h"
  "${generated_dir}/osdep.h"
  DESTINATION "${header_dir}")

list(JOIN pc_requires_private " " pc_requires_private)
configure_file(cmake/c-client.pc.in c-client.pc @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/c-client.pc"
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
