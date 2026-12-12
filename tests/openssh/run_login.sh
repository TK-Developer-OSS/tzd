#!/bin/bash
# OpenSSH on libd (task #83 step 6), on the host's loopback: sshd as the
# current user on 127.0.0.1 (a high port), a fresh host key and user key,
# then ssh runs a command, scp copies a file up and sftp gets it back
# (3 MB of random bytes, compared).  The agent and the user's own keys and
# config are not used (-F none, IdentityAgent=none).
#   SSH_LIBC=libd tests/openssh/build_tzd.sh; tests/openssh/run_login.sh
set -e
T=$(cd "$(dirname "$0")" && pwd); R=$T/../..
B=$R/work/openssh/tzd-libd; PORT=${PORT:-22722}
for b in sshd sshd-session sshd-auth ssh scp sftp sftp-server ssh-keygen; do
  [ -x "$B/$b" ] || { echo "missing $B/$b (SSH_LIBC=libd tests/openssh/build_tzd.sh)"; exit 1; }
done
D=$(mktemp -d); chmod 700 "$D"
cleanup() { [ -f "$D/sshd.pid" ] && kill "$(cat "$D/sshd.pid")" 2>/dev/null; rm -rf "$D"; }
trap cleanup EXIT
"$B/ssh-keygen" -q -t ed25519 -N '' -f "$D/host_ed25519"
"$B/ssh-keygen" -q -t ed25519 -N '' -f "$D/user"
cp "$D/user.pub" "$D/authorized_keys"; chmod 600 "$D/authorized_keys"
cat >"$D/sshd_config" <<CFG
Port $PORT
ListenAddress 127.0.0.1
HostKey $D/host_ed25519
AuthorizedKeysFile $D/authorized_keys
PidFile $D/sshd.pid
StrictModes no
SshdSessionPath $B/sshd-session
SshdAuthPath $B/sshd-auth
Subsystem sftp $B/sftp-server
CFG
"$B/sshd" -D -e -f "$D/sshd_config" >"$D/sshd.log" 2>&1 &
for i in $(seq 50); do grep -q "Server listening" "$D/sshd.log" && break; sleep 0.2; done
C=(-F none -i "$D/user" -o IdentityAgent=none -o IdentitiesOnly=yes -o BatchMode=yes
   -o StrictHostKeyChecking=no -o UserKnownHostsFile="$D/kh")
ok=1
out=$(timeout 120 "$B/ssh" "${C[@]}" -p "$PORT" 127.0.0.1 'echo LOGIN-OK $(id -un)' 2>&1) || ok=0
echo "ssh: $out"; echo "$out" | grep -q "^LOGIN-OK" || ok=0
head -c 3000000 /dev/urandom >"$D/blob"
timeout 120 "$B/scp" "${C[@]}" -P "$PORT" -S "$B/ssh" "$D/blob" "127.0.0.1:$D/blob.scp" \
  && cmp -s "$D/blob" "$D/blob.scp" && echo "scp: 3 MB up, same" || { echo "scp: FAILED"; ok=0; }
echo "get $D/blob $D/blob.sftp" | timeout 120 "$B/sftp" "${C[@]}" -P "$PORT" -S "$B/ssh" -b - 127.0.0.1 >/dev/null \
  && cmp -s "$D/blob" "$D/blob.sftp" && echo "sftp: 3 MB down, same" || { echo "sftp: FAILED"; ok=0; }
if [ $ok = 1 ]; then echo "SSH OK"; else tail -20 "$D/sshd.log"; echo "SSH FAILED"; exit 1; fi
