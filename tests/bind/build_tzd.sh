#!/bin/bash
# bind-utils from BIND 9.20.31 (dig, host, nslookup, delv) built with TzD
# against libd (task #90), static.  Dependencies built the same way into
# work/bind/deps: libuv 1.53.0 (CMake) and userspace-rcu 0.15.7; OpenSSL
# 3.5.6 from TzOS.  Built as released (no source changes, 2026-12-05).
# pkg-config sees only work/bind/deps (PKG_CONFIG_LIBDIR): the host's .pc
# files (readline, libcap, ...) describe host libraries.
#   tests/bind/build_tzd.sh [libuv|urcu|bind ...]   (default: all)
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
D=$R/work/dist; W=$R/work/bind; P=$W/deps; S=$W/src
mkdir -p "$P" "$S"
cat >"$W/cc-tzd-libd.sh" <<CC
#!/bin/sh
exec $R/bin/tzd --libd -w "\$@"
CC
chmod +x "$W/cc-tzd-libd.sh"
CC="$W/cc-tzd-libd.sh"; J=${TZD_JOBS:-2}
# libuv and BIND were checked against their release signatures when
# fetched, userspace-rcu against its .sha256 (work/dist/SHA256SUMS).
(cd "$D" && grep -E " (libuv-v1.53.0|userspace-rcu-0.15.7|bind-9.20.31)\.tar" SHA256SUMS | sha256sum -c --quiet)
unpack() { rm -rf "$S/$1"; mkdir -p "$S/$1"; tar xf "$D/$2" -C "$S/$1" --strip-components=1; cd "$S/$1"
  for pp in "$T"/patches/$1-*.patch; do [ -f "$pp" ] && patch -p1 -s <"$pp"; done; true; }
fail() { echo "$1 failed:"; grep -E "error:|sorry|undefined reference" "$2" | sed 's/^[^:]*:[0-9]*:[0-9]*: //' | sort | uniq -c | sort -rn | head -25; exit 1; }

do_libuv() {
  unpack libuv libuv-v1.53.0.tar.gz
  mkdir -p build && cd build
  CC="$CC" CFLAGS="-O2 -include $T/tzd-libuv.h" cmake .. -DCMAKE_INSTALL_PREFIX="$P" -DBUILD_SHARED_LIBS=OFF \
    -DLIBUV_BUILD_SHARED=OFF -DLIBUV_BUILD_TESTS=OFF -DLIBUV_BUILD_BENCH=OFF >cfg.log 2>&1 || { tail -20 cfg.log; exit 1; }
  make -k -j"$J" >make.log 2>&1 || fail libuv make.log
  make install >inst.log 2>&1
}
do_urcu() {
  unpack urcu userspace-rcu-0.15.7.tar.bz2
  # The library only (include/, src/): the tests and the documentation
  # examples are not built.
  CC="$CC" CFLAGS="-O2 -include $T/tzd-urcu.h" ./configure --prefix="$P" --disable-shared --enable-static \
    --enable-compiler-atomic-builtins >cfg.log 2>&1 || { tail -20 cfg.log; exit 1; }
  make -k -j"$J" -C include >make.log 2>&1 && make -k -j"$J" -C src >>make.log 2>&1 || fail urcu make.log
  { make -C include install && make -C src install; } >inst.log 2>&1
}
do_bind() {
  unpack bind bind-9.20.31.tar.xz
  OS=$R/work/openssl/tzd-libd
  CC="$CC" CFLAGS="-O2 -include $T/tzd-bind.h" LDFLAGS=-static PKG_CONFIG_PATH="$P/lib/pkgconfig" PKG_CONFIG_LIBDIR="$P/lib/pkgconfig" \
  LIBUV_CFLAGS="-I$P/include" LIBUV_LIBS="$P/lib/libuv.a" \
  LIBURCU_CFLAGS="-I$P/include" LIBURCU_LIBS="$P/lib/liburcu-memb.a $P/lib/liburcu-cds.a $P/lib/liburcu-common.a" \
  OPENSSL_CFLAGS="-I$OS/include" OPENSSL_LIBS="$OS/libssl.a $OS/libcrypto.a" \
  ./configure --prefix=/usr --sysconfdir=/etc --disable-shared --enable-static \
    --disable-doh --without-libxml2 --without-json-c --without-lmdb --without-gssapi \
    --without-jemalloc --without-libidn2 --without-cmocka --without-zlib --disable-linux-caps \
    --disable-dnstap --disable-geoip --disable-leak-detection --without-readline >cfg.log 2>&1 || { tail -30 cfg.log; exit 1; }
  make -k -j"$J" >make.log 2>&1 || fail bind make.log
  ls -la bin/dig/dig bin/dig/host bin/dig/nslookup bin/delv/delv
}
for x in ${@:-libuv urcu bind}; do echo "== $x"; "do_$x"; done
