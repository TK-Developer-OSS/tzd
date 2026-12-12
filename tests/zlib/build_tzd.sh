#!/bin/bash
# zlib 1.3.1 built with TzD (task #83, the scratch system): every .c through
# cc1tzd, static, against libd (default) or libc2d (ZLIB_LIBC=host).
# `make test` runs zlib's own checks (example, minigzip) on the result.
#   tests/zlib/build_tzd.sh   -> work/zlib/tzd-libd/libz.a (+ zlib.h)
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
W=$R/work/zlib; TGZ=$W/zlib-1.3.1.tar.gz
MODE=--libd; B=$W/tzd-libd
[ "${ZLIB_LIBC:-}" = host ] && { MODE=--host; B=$W/tzd-host; }
[ -f "$TGZ" ] || { echo "missing $TGZ (github.com/madler/zlib releases)"; exit 1; }
echo "9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23  $TGZ" | sha256sum -c --quiet
rm -rf "$B"; mkdir -p "$B"; tar xzf "$TGZ" -C "$B" --strip-components=1; cd "$B"
cat >cc-tzd.sh <<CC
#!/bin/sh
exec $R/bin/tzd $MODE -include $T/tzd-zlib.h "\$@"
CC
chmod +x cc-tzd.sh
CC="$B/cc-tzd.sh" CFLAGS="-O2" ./configure --static >cfg.log 2>&1 || { tail -20 cfg.log; exit 1; }
make -j"${TZD_JOBS:-2}" >make.log 2>&1 || { grep -E "error:|undefined" make.log | head -30; exit 1; }
make test 2>&1 | tee test.log | tail -8
grep -q "\*\*\* zlib test OK \*\*\*" test.log && grep -q "\*\*\* zlib 64-bit test OK \*\*\*" test.log \
  || { echo "zlib: tests FAILED (log: $B/test.log)"; exit 1; }
echo "zlib: $B/libz.a"
