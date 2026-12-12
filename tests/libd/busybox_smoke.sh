#!/bin/bash
# libd (task #83): busybox built against libd (tests/userland/build_busybox.sh
# with BB_LIBC=libd), run on the host: each applet's output is compared
# with the expected text.  Only unprivileged applets (no mount, ifconfig,
# halt, network servers).
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
BB=${BB:-$R/work/busybox/build-libd/busybox}
[ -x "$BB" ] || { echo "no $BB (BB_LIBC=libd tests/userland/build_busybox.sh)"; exit 1; }
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; cd "$D"
pass=0; fail=0
t() {  # t name expected command...
  local n=$1 e=$2; shift 2
  local o; o=$("$@" 2>&1); local rc=$?
  if [ "$o" = "$e" ]; then pass=$((pass+1)); echo "ok   $n"
  else fail=$((fail+1)); echo "FAIL $n (rc=$rc)"; echo "  want: $(printf %s "$e" | head -c 200)"; echo "  got:  $(printf %s "$o" | head -c 300)"; fi
}
printf 'b\na\nc\na\n' >in.txt
t echo "hello world" "$BB" echo hello world
t cat "$(cat in.txt)" "$BB" cat in.txt
t sort "$(printf 'a\na\nb\nc')" "$BB" sort in.txt
t sort-u-r "$(printf 'c\nb\na')" "$BB" sort -u -r in.txt
t uniq "$(printf 'a\nb\nc')" sh -c "'$BB' sort in.txt | '$BB' uniq"
t wc "4 4 8 in.txt" sh -c "'$BB' wc in.txt | tr -s ' ' | sed 's/^ //'"
t head "$(printf 'b\na')" "$BB" head -n 2 in.txt
t tail "$(printf 'c\na')" "$BB" tail -n 2 in.txt
t grep "$(printf 'a\na')" "$BB" grep a in.txt
t grep-v-c "2" "$BB" grep -v -c a in.txt
t grep-E "$(printf 'b\nc')" "$BB" grep -E '^(b|c)$' in.txt
t sed "$(printf 'B\na\nc\na')" "$BB" sed 's/b/B/' in.txt
t sed-n "a" "$BB" sed -n '2p' in.txt
t mkdir-ls "x" sh -c "'$BB' mkdir -p d/e && '$BB' touch d/x && '$BB' ls d | '$BB' grep x"
t cp-mv "$(cat in.txt)" sh -c "'$BB' cp in.txt d/c && '$BB' mv d/c d/m && '$BB' cat d/m"
t ln "in.txt" sh -c "'$BB' ln -s in.txt l && '$BB' readlink l 2>/dev/null || readlink l"
t chmod "-rw-------" sh -c "'$BB' chmod 600 in.txt && '$BB' ls -l in.txt | cut -c1-10"
t rm "gone" sh -c "'$BB' rm -r d && [ ! -e d ] && echo gone"
t dd "4+0 records in" sh -c "'$BB' dd if=/dev/zero of=z bs=512 count=4 2>&1 | head -1"
t md5sum "d41d8cd98f00b204e9800998ecf8427e  -" sh -c "printf '' | '$BB' md5sum"
t sha256sum "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  -" sh -c "printf abc | '$BB' sha256sum"
t date "1970-01-02" "$BB" date -u -d @86400 +%Y-%m-%d
t env "X=1" sh -c "'$BB' env -i X=1"
t id "$(id -u)" "$BB" id -u
t pwd "$D" "$BB" pwd
t uname "$(uname -s)" "$BB" uname -s
t true "" "$BB" true
t false "1" sh -c "'$BB' false; echo \$?"
t yes "$(printf 'y\ny')" sh -c "'$BB' yes | head -2"
t sleep "" "$BB" sleep 0
t du "ok" sh -c "'$BB' du -s . >/dev/null && echo ok"
t df "ok" sh -c "'$BB' df / >/dev/null && echo ok"
t ps "ok" sh -c "'$BB' ps >/dev/null && echo ok"
t free "ok" sh -c "'$BB' free >/dev/null && echo ok"
t uptime "ok" sh -c "'$BB' uptime >/dev/null && echo ok"
t cryptpw-sha512 '$6$saltsalt$YTeBOLnmm3CoeJTzBuijUEtOEWCqrw/nQ8/AeMmON4LGp3k0ZiMjC1OdqzWFUAfDQBvYkOch9BWtQTBcZ1E/p0' "$BB" cryptpw -m sha512 -S saltsalt hello
echo "pass=$pass fail=$fail"
[ $fail = 0 ]
