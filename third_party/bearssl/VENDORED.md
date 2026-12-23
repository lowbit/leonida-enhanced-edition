# BearSSL, the part the update check needs

From [BearSSL](https://bearssl.org) 0.6 by Thomas Pornin (`https://bearssl.org/bearssl-0.6.tar.gz`, SHA-256
`6705bba1714961b41a728dfc5debbe348d2966c117649392f8c8139efc83ff14`), MIT licence ([LICENSE](LICENSE)).

`inc/` is complete. `src/` has only the files the linker takes for [`src/update_check.c`](../../src/update_check.c): a TLS 1.2 client
with AES-GCM and ChaCha20, and the check of a certificate. No file is changed. A function from another file is missing at the link:
copy that file here too.
