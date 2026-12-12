#!/bin/bash
# Apache httpd 2.4.71 built with TzD against libd (task #91): static, every
# module built in (no DSO: TzOS has no dlopen), event MPM, mod_ssl on
# TzOS's OpenSSL 3.5.6, mod_deflate on zlib 1.3.1, mod_proxy_fcgi for
# PHP-FPM (#88).  Needs tests/httpd/build_deps.sh, tests/openssl/build_tzd.sh
# (OSSL_LIBC=libd) and tests/zlib/build_tzd.sh first.
#   tests/httpd/build_tzd.sh   -> work/httpd/inst (prefix /usr/local/apache2)
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
D=$R/work/dist; W=$R/work/httpd; P=$W/deps; B=$W/src/httpd
CC="$W/cc-tzd-libd.sh"
(cd "$D" && grep -E " httpd-2.4.71\.tar" SHA256SUMS | sha256sum -c --quiet)
[ -f "$P/lib/libaprutil-1.a" ] || { echo "run tests/httpd/build_deps.sh first"; exit 1; }
# OpenSSL and zlib as prefixes (include/, lib/) for configure.
OS=$R/work/openssl/tzd-libd; Z=$R/work/zlib/tzd-libd
[ -f "$OS/libssl.a" ] && [ -f "$Z/libz.a" ] || { echo "need OpenSSL (OSSL_LIBC=libd) and zlib (libd) builds"; exit 1; }
rm -rf "$W/ssl" "$W/z"; mkdir -p "$W/ssl/lib" "$W/z/include" "$W/z/lib"
ln -s "$OS/include" "$W/ssl/include"; ln -s "$OS/libssl.a" "$OS/libcrypto.a" "$W/ssl/lib/"
ln -s "$Z/zlib.h" "$Z/zconf.h" "$W/z/include/"; ln -s "$Z/libz.a" "$W/z/lib/"
# pkg-config files for this OpenSSL: without them httpd's configure asks
# pkg-config and gets the host system's openssl.pc instead.
mkdir -p "$W/ssl/lib/pkgconfig"
for pc in openssl libssl libcrypto; do
  case $pc in libcrypto) L="-lcrypto" ;; libssl) L="-lssl -lcrypto" ;; *) L="-lssl -lcrypto" ;; esac
  cat >"$W/ssl/lib/pkgconfig/$pc.pc" <<PC
prefix=$W/ssl
includedir=\${prefix}/include
libdir=\${prefix}/lib
Name: $pc
Description: OpenSSL 3.5.6 built with TzD (libd)
Version: 3.5.6
Cflags: -I\${includedir}
Libs: -L\${libdir} $L
PC
done
rm -rf "$B"; mkdir -p "$B"; tar xjf "$D/httpd-2.4.71.tar.bz2" -C "$B" --strip-components=1; cd "$B"
for pp in "$T"/patches/httpd-*.patch; do [ -f "$pp" ] && patch -p1 -s <"$pp"; done
PKG_CONFIG_PATH="$W/ssl/lib/pkgconfig" PKG_CONFIG_LIBDIR="$W/ssl/lib/pkgconfig" \
CC="$CC" CFLAGS=-O2 LDFLAGS=-static ./configure --prefix=/usr/local/apache2 \
  --with-apr="$P/bin/apr-1-config" --with-apr-util="$P/bin/apu-1-config" \
  --with-pcre="$P/bin/pcre2-config" --with-mpm=event --disable-so \
  --enable-mods-static=most --enable-ssl --with-ssl="$W/ssl" \
  --enable-deflate --with-z="$W/z" --enable-proxy --enable-proxy-fcgi \
  --enable-rewrite --enable-headers --enable-status --enable-info \
  --disable-lua --disable-brotli --disable-http2 --disable-md --disable-xml2enc \
  --disable-proxy-html >cfg.log 2>&1 || { tail -30 cfg.log; exit 1; }
make -k -j"${TZD_JOBS:-2}" >make.log 2>&1 || {
  grep -E "error:|sorry|undefined reference" make.log | sort | uniq -c | sort -rn | head -30; exit 1; }
rm -rf "$W/inst"; make install DESTDIR="$W/inst" >inst.log 2>&1
echo "httpd: $W/inst/usr/local/apache2/bin/httpd"
"$W/inst/usr/local/apache2/bin/httpd" -V | head -12
