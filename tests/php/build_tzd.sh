#!/bin/bash
# PHP 8.6.0 built with TzD against libd (task #88): the CLI (/usr/bin/php)
# and PHP-FPM (behind Apache's mod_proxy_fcgi, #91), static.  SQLite 3.54.1
# (#92, MariaDB's place) for sqlite3 and pdo_sqlite; OpenSSL 3.5.6 and
# zlib 1.3.1 from TzOS.  No libxml2 (dom, xml, simplexml, xmlreader,
# xmlwriter off), no opcache JIT, no PCRE JIT (bundled PCRE2), no mbregex.
# configure runs through cc1tzd.
#   tests/php/build_tzd.sh   -> work/php/inst (prefix /usr)
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
D=$R/work/dist; W=$R/work/php; B=$W/src
(cd "$D" && grep -E " php-8.6.0\.tar" SHA256SUMS | sha256sum -c --quiet)
OS=$R/work/openssl/tzd-libd; Z=$R/work/zlib/tzd-libd; SQ=$R/work/sqlite/tzd-libd
for f in "$OS/libssl.a" "$Z/libz.a" "$SQ/libsqlite3.a"; do [ -f "$f" ] || { echo "missing $f"; exit 1; }; done
mkdir -p "$W"
INC=; [ -f "$T/tzd-php.h" ] && INC="-include $T/tzd-php.h"
cat >"$W/cc-tzd-libd.sh" <<CC
#!/bin/sh
exec $R/bin/tzd --libd -w $INC "\$@"
CC
chmod +x "$W/cc-tzd-libd.sh"
rm -rf "$B"; mkdir -p "$B"; tar xJf "$D/php-8.6.0.tar.xz" -C "$B" --strip-components=1; cd "$B"
for pp in "$T"/patches/*.patch; do [ -f "$pp" ] && patch -p1 -s <"$pp"; done
CC="$W/cc-tzd-libd.sh" CFLAGS=-O2 LDFLAGS=-static \
OPENSSL_CFLAGS="-I$OS/include" OPENSSL_LIBS="$OS/libssl.a $OS/libcrypto.a" \
ZLIB_CFLAGS="-I$Z" ZLIB_LIBS="$Z/libz.a" \
SQLITE_CFLAGS="-I$SQ" SQLITE_LIBS="$SQ/libsqlite3.a" \
./configure --prefix=/usr --sysconfdir=/etc/php --with-config-file-path=/etc/php \
  --enable-cli --enable-fpm --disable-cgi --disable-phpdbg \
  --without-libxml --disable-dom --disable-simplexml --disable-xml --disable-xmlreader \
  --disable-xmlwriter --disable-opcache-jit --without-pcre-jit --without-pear \
  --with-openssl --with-zlib --with-sqlite3 --with-pdo-sqlite \
  --enable-mbstring --disable-mbregex --without-iconv --disable-fileinfo \
  --enable-sockets --disable-gcc-global-regs >cfg.log 2>&1 || { tail -30 cfg.log; exit 1; }
make -k -j"${TZD_JOBS:-2}" >make.log 2>&1 || true
echo "=== compile errors (cc1tzd), by kind ==="
grep -E "error:|sorry" make.log | sed 's/^[^:]*:[0-9]*:[0-9]*: //' | sort | uniq -c | sort -rn | head -40
ls -la sapi/cli/php sapi/fpm/php-fpm 2>/dev/null || { echo "(not linked yet)"; exit 1; }
rm -rf "$W/inst"; make install-cli install-fpm INSTALL_ROOT="$W/inst" >inst.log 2>&1 || true
echo "php: $B/sapi/cli/php"
