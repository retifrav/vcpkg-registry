# Maintainer notes

<!-- MarkdownTOC -->

- [Updating to a new version](#updating-to-a-new-version)
    - [What changed with 8.24.0](#what-changed-with-8240)
- [wolfSSL BIO retry flags](#wolfssl-bio-retry-flags)

<!-- /MarkdownTOC -->

## Updating to a new version

`REF` is the commit of upstream's release tag (*`curl-8_24_0` is `e84766b621302deca6061aa5687a24e73bfaabbe`*). As the sources come from the tag and not from a release tarball, `include/curl/curlver.h` keeps the version of the development tree, with a `-DEV` suffix (*`LIBCURL_VERSION "8.24.0-DEV"`, which `curl_version_info()` and `curl -V` report as well*): only upstream's `scripts/maketgz`, which makes the release tarballs, writes the plain version into it. 8.23.0 had the same.

`001-dependencies-and-installation.patch` makes upstream's `CMakeLists.txt` find the dependencies through the configs of this registry's ports (*`zlib::zlib`, `brotlicommon` and `brotlidec`, `zstd::zstd`, `nghttp2::nghttp2`, `wolfssl::wolfssl`, OpenSSL in CONFIG mode*) instead of upstream's find modules, which the portfile deletes, and replaces upstream's installation with the common `Installing.cmake`. It changes the dependency blocks of the top-level `CMakeLists.txt`, so it needs rebasing on most updates. What to check after that:

- 8.24.0 renamed the internal macro `HAVE_LIBZ` to `CURL_HAVE_ZLIB` (*"build: rename internal macro `HAVE_LIBZ` to avoid wolfSSL interference" in `RELEASE-NOTES`*), and the patch sets that variable itself. A patch that still sets the old name builds without an error, while zlib is compiled out, as `lib/version.c` and `lib/content_encoding.c` check the macro. So check that a build with the `zlib` feature has `#define CURL_HAVE_ZLIB 1` in `curl_config.h` of the buildtrees (*`<triplet>-rel/lib/curl_config.h`*), and compare its `#define` lines with those of the previous version (*`rg '^#define' curl_config.h | sort`*), which shows a rename like this one. From 8.23.0 to 8.24.0 (*the default features with `http2`, x64-linux, 2026-12-21*) the only other differences were upstream's own: `HAVE_EXPLICIT_BZERO` added, `HAVE_LINUX_TCP_H` and `HAVE_WC_DES_ECBENCRYPT` gone
- `curl -V` of a `tool` build lists `libz` among the features, and only `http https ws wss` as protocols (*`http ws` without a TLS backend*)
- upstream's library order workaround for GCC stays removed: its `CURL::OpenSSL_Crypto`, `CURL::ZLIB` and `CURL::win32_winsock` targets end up in the exported link interface, but only upstream's own config defines them. The installed `curlTargets.cmake` has only targets of the ports and `Threads::Threads` in `INTERFACE_LINK_LIBRARIES`
- new options and dependencies in the diff of the top-level `CMakeLists.txt` between the two tags
- `tests/curl/test-curl-tool.sh` with a `tool` build of each TLS back end, and the dependents (*`proj[curl]`*)

Microsoft's port has nothing to take over for 8.24.0: it was still at 8.23.0 in the pinned vcpkg on 2026-12-21.

### What changed with 8.24.0

These changes of 8.24.0 can be noticed by consumers:

- NTLM is gone ("NTLM: drop support"), together with the `CURL_ENABLE_NTLM` option. 8.23.0 had no NTLM either (*it is not among the features of `curl -V` there*), so `CURLAUTH_ANY` offers the same methods as before
- curl's own MD5 and SHA-256 code is removed ("md5, sha256: drop local crypto implementations"), so hashing needs a TLS backend. The default features have `wolfssl`, so a default build keeps Digest authentication and AWS SigV4 signing (*both checked against a local server on 2026-12-21, Digest with SHA-256*), and so do the builds with `openssl`. A build without a TLS backend (*`curl[core,brotli,zlib,zstd]`*) has neither: `Curl_md5it()` is no longer compiled there and `Curl_sha256it()` returns `CURLE_NOT_BUILT_IN`, so `Curl_auth_is_digest_supported()` returns `FALSE` (*checked with `curl[core,tool,brotli,zlib,zstd]` against the same server: `--digest` sends no answer to the challenge and ends with its 401, and `--aws-sigv4` fails with exit 4, `CURLE_NOT_BUILT_IN`*)
- the OpenSSL backend no longer matches a host name against the common name of a certificate that has no subject alternative names ("openssl: remove the common name fallback")
- content decoding rejects incomplete zlib, brotli and zstd streams
- CMake fails for OpenSSL older than 3.0.0 ("cmake: verify OpenSSL 3+ version early"). It reads `OPENSSL_VERSION`, which the config of the registry's `openssl` port sets
- with wolfSSL a verified connection needs the peer's certificate after every handshake, resumed ones included ("wolfssl: require a peer certificate when verifying", `51336038`), and wolfSSL keeps it in a resumed session only when built with `SESSION_CERTS`. So the `wolfssl` feature requires `wolfssl` 5.9.4#2, which enables that; with 5.9.4#1 every resumed connection failed with exit 60 (`unable to get peer certificate`). The details and the local check are in `.claude/notes/wolfssl-curl-tls.md`

## wolfSSL BIO retry flags

`002-wolfssl-bio-retry-flags.patch` works around a bug in `lib/vtls/wolfssl.c`, which is still there in 8.24.0 and in upstream `master` as of `61c28d4bd311` (*2026-12-21*), so check it on every update and drop the patch once upstream has fixed it.

cURL gives wolfSSL its own BIO, and on `CURLE_AGAIN` that BIO sets the retry flags (*`wolfSSL_BIO_set_retry_read()`/`wolfSSL_BIO_set_retry_write()`*), but it clears them (*`wolfSSL_BIO_clear_retry_flags()`*) only when `USE_FULL_BIO` is defined. That one depends on `HAVE_WOLFSSL_BIO_SET_SHUTDOWN`, and `wolfSSL_BIO_set_shutdown()` (*as well as `wolfSSL_BIO_clear_retry_flags()`*) is only compiled with `OPENSSL_ALL`, while the `wolfssl` port has `WOLFSSL_OPENSSLEXTRA` but not that. So once the flags are set, they stay set, and then wolfSSL reports any later failure of the BIO, such as a connection reset or a closed connection, as `WOLFSSL_ERROR_WANT_READ`. cURL keeps calling `wolfSSL_connect()` in a busy loop at 100% CPU until the timeout and fails with `28` (*`CURLE_OPERATION_TIMEDOUT`*) instead of `35` (*`CURLE_SSL_CONNECT_ERROR`*) right away, and without an explicit timeout that takes up to 300 seconds (*libcurl's default connect timeout*). It happens with wolfSSL `5.8.4` and `5.9.4` alike.

The patch clears the flags with `wolfSSL_BIO_clear_flags()`, which is available without `OPENSSL_ALL`, in the `#else` branches of both `wssl_bio_cf_out_write()` and `wssl_bio_cf_in_read()`. With `USE_FULL_BIO` defined (*if the `wolfssl` port ever gets `OPENSSL_ALL`*) it does nothing.

It showed up in `tests/curl/test-curl-tool.sh` as badssl.com checks failing with `curl: (28) Recv failure: Connection reset by peer` after the full timeout, when wolfSSL `5.9.4` had ML-KEM enabled by default (*see the `WOLFSSL_MLKEM` comment in the `wolfssl` portfile*) and badssl.com was resetting some of the connections with its larger ClientHello. Note that the error message is right and only the exit code is wrong, because the message comes from the socket filter, before wolfSSL turns the failure into `WANT_READ`.

To check whether the patch is still needed, build the port without it and point the tool at a local server that resets the connection as soon as it gets the ClientHello:

``` sh
$ python3 -c "
import socket, struct
s = socket.create_server(('127.0.0.1', 4434))
c, _ = s.accept()
c.recv(65536)
c.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))
c.close()
" &
$ time ./curl -sS -m 4 -o /dev/null --connect-to x.test:443:127.0.0.1:4434 https://x.test/; echo "exit $?"
```

With the bug it takes the whole 4 seconds (*with `user` + `sys` time close to `real`*) and exits with `28`, without the bug it exits with `35` in a few milliseconds. With `--trace-config ssl` the bug shows as `wolfSSL_connect() -> -1, detail=2` repeating hundreds of thousands of times after `bio_read(len=5) -> 56, 0`.
