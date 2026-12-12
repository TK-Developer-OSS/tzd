#!/bin/bash
# net-tools 2.10 built with TzD against libd (task #89): ifconfig, netstat,
# route, arp, hostname, ipmaddr, iptunnel, mii-tool, nameif, plipconfig,
# rarp, slattach.  Static; built with -j1 (the Makefile generates version.h
# without declaring the dependency, as Arch also notes).  Exotic protocol and hardware families are off
# (only UNIX, INET, INET6 and the common link types).
#   tests/net-tools/build_tzd.sh   -> work/net-tools/tzd-libd/
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
W=$R/work/net-tools; TXZ=$R/work/dist/net-tools-2.10.tar.xz; B=$W/tzd-libd
echo "b262435a5241e89bfa51c3cabd5133753952f7a7b7b93f32e08cb9d96f580d69  $TXZ" | sha256sum -c --quiet
rm -rf "$B"; mkdir -p "$B"; tar xJf "$TXZ" -C "$B" --strip-components=1; cd "$B"
for pp in "$T"/patches/*.patch; do [ -f "$pp" ] && patch -p1 -s <"$pp"; done; true
for o in AFIPX AFATALK AFAX25 AFNETROM AFROSE AFX25 AFASH HWARC HWSLIP HWSTRIP HWTR HWAX25 \
         HWROSE HWNETROM HWX25 HWFR HWFDDI HWHIPPI HWASH HWHDLCLAPB HWIRDA HWIB \
         FW_MASQUERADE HOSTNAME_SYMLINKS SELINUX; do
  sed -i "s/^\(bool .*\) HAVE_$o [yn]$/\1 HAVE_$o n/" config.in
done
yes "" | make config >cfg.log 2>&1
CFLAGS="-O2" LDFLAGS="-static" make -j1 CC="$R/bin/tzd --libd" >make.log 2>&1 \
  || { grep -E "error:|undefined|trap" make.log | sort | uniq -c | sort -rn | head -30; exit 1; }
echo "net-tools: $B"; ls arp hostname ifconfig ipmaddr iptunnel mii-tool nameif netstat plipconfig rarp route slattach 2>&1
