---
title: Mbed TLS is built without its own locks
date: 2027-01-01
scope: engine/net/tls_stream.cpp
concepts: tls, mbedtls, threads, leak, certificate-error
---
`MBEDTLS_THREADING_C` is off, and sessions share the PSA key store and each trusted root's RSA numbers. Two
sessions on two threads spoil each other: a false "peer certificate was not OK", or a leak in
`psa_import_key` or `mbedtls_mpi_core_get_mont_r2_unsafe`. `tls_stream.cpp` holds one lock around the
library (`library_lock`); a new call into it from another function takes that lock too.
