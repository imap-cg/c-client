# c-client

c-client is a C library for reading and sending mail. It supports IMAP, POP3,
NNTP, SMTP and local mailbox files.

Mark Crispin wrote it, first at Stanford University and later at the University
of Washington, where it was part of the IMAP Toolkit. Eduardo Chappa has
maintained and extended it since 2013 as part of the
[Alpine](https://alpineapp.email/) mail program. This repository starts from
Alpine's version, with its history, and makes it available as a library that
other programs can use.

It has not been released yet.

## Build

You need CMake 3.16 or later, a C compiler, OpenSSL 1.1.1 or later, MIT
Kerberos and pkg-config. Only Linux is supported by this build so far.

```sh
cmake -B build
cmake --build build
ctest --test-dir build
sudo cmake --install build
```

| Option | Default | Meaning |
| --- | --- | --- |
| `BUILD_SHARED_LIBS` | `ON` | Build a shared library. `OFF` builds a static one |
| `USE_OPENSSL` | `ON` | Support TLS |
| `USE_KERBEROS` | `ON` | Support Kerberos logins |
| `MAIL_SPOOL_DIR` | `/var/mail` | Folder with the system mailboxes |

The mail servers and tools of the IMAP Toolkit, such as `imapd` and `mailutil`,
are still in the source and are built with the original makefiles. See
[docs/BUILD](docs/BUILD).

## Use it in a program

```sh
cc program.c $(pkg-config --cflags --libs c-client)
```

A program includes `c-client.h` and has to define the `mm_` functions that the
library calls, for example to ask for a password.
`mm_login_method` is optional, and only needed for OAuth logins. If your
functions are in a static library, keep it in the same source file as `mm_login`.
The linker can leave it out otherwise.
[tests/read_local_mailbox.c](tests/read_local_mailbox.c) is a small working
example. [docs/internal.txt](docs/internal.txt) describes the programming interface.

## License

Apache License 2.0. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
