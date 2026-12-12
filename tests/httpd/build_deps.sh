#!/bin/bash
# Libraries Apache httpd 2.4 needs, built with TzD against libd (task #91),
# static, into work/httpd/deps (prefix): PCRE2 10.49 (8-bit, no JIT),
# expat 2.11.0, APR 1.7.6, APR-util 1.6.6 (expat; no crypto, DBD or LDAP).
# configure runs through cc1tzd too (as for coreutils on libd).
#   tests/httpd/build_deps.sh [pcre2|expat|apr|aprutil ...]   (default: all)
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
D=$R/work/dist; W=$R/work/httpd; P=$W/deps; S=$W/src
mkdir -p "$P" "$S"
cat >"$W/cc-tzd-libd.sh" <<CC
#!/bin/sh
exec $R/bin/tzd --libd -w "\$@"
CC
chmod +x "$W/cc-tzd-libd.sh"
CC="$W/cc-tzd-libd.sh"
J=${TZD_JOBS:-2}
# Checksums: Apache's .sha256 files; PCRE2 and expat were checked against
# their release signatures when fetched (work/dist/SHA256SUMS).
(cd "$D" && grep -E " (pcre2-10.49|expat-2.11.0|apr-1.7.6|apr-util-1.6.6)\.tar" SHA256SUMS | sha256sum -c --quiet)
unpack() { rm -rf "$S/$1"; mkdir -p "$S/$1"; tar xf "$D/$2" -C "$S/$1" --strip-components=1; cd "$S/$1"
  for pp in "$T"/patches/$1-*.patch; do [ -f "$pp" ] && patch -p1 -s <"$pp"; done; true; }
fail() { echo "$1 failed:"; grep -E "error:|sorry|undefined reference" "$2" | sort | uniq -c | sort -rn | head -25; exit 1; }

do_pcre2() {
  unpack pcre2 pcre2-10.49.tar.bz2
  CC="$CC" CFLAGS=-O2 ./configure --prefix="$P" --disable-shared --enable-static \
    --disable-jit --disable-pcre2grep-libz --disable-pcre2grep-libbz2 >cfg.log 2>&1 || { tail -20 cfg.log; exit 1; }
  make -j"$J" >make.log 2>&1 || fail pcre2 make.log
  make install >inst.log 2>&1
}
do_expat() {
  unpack expat expat-2.11.0.tar.bz2
  CC="$CC" CFLAGS=-O2 ./configure --prefix="$P" --disable-shared --enable-static \
    --without-docbook --without-examples --without-tests >cfg.log 2>&1 || { tail -20 cfg.log; exit 1; }
  make -j"$J" >make.log 2>&1 || fail expat make.log
  make install >inst.log 2>&1
}
do_apr() {
  unpack apr apr-1.7.6.tar.bz2
  CC="$CC" CFLAGS=-O2 ./configure --prefix="$P" --disable-shared --enable-static \
    --enable-threads --disable-dso >cfg.log 2>&1 || { tail -20 cfg.log; exit 1; }
  make -j"$J" >make.log 2>&1 || fail apr make.log
  make install >inst.log 2>&1
}
do_aprutil() {
  unpack aprutil apr-util-1.6.6.tar.bz2
  CC="$CC" CFLAGS=-O2 ./configure --prefix="$P" --with-apr="$P" --with-expat="$P" \
    --without-crypto --without-openssl --without-ldap --without-pgsql --without-mysql \
    --without-sqlite2 --without-sqlite3 --without-oracle --without-odbc --without-freetds \
    --without-berkeley-db --without-gdbm --without-ndbm --without-iconv >cfg.log 2>&1 || { tail -20 cfg.log; exit 1; }
  make -j"$J" >make.log 2>&1 || fail apr-util make.log
  make install >inst.log 2>&1
}
for x in ${@:-pcre2 expat apr aprutil}; do echo "== $x"; "do_$x"; done
echo "deps: $P"; ls "$P/lib"
