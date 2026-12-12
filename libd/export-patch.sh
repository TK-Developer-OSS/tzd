#!/bin/bash
# Write libd/musl.patch from the libd musl tree (work/libd/musl): every
# change since the pristine import, new files included.
set -e
L=$(cd "$(dirname "$0")" && pwd); M=$L/../work/libd/musl
cd "$M"
git add -A -N src include arch >/dev/null
# Against the pristine import (the first commit), not HEAD: changes may
# have been committed in this tree since.
BASE=$(git rev-list --max-parents=0 HEAD)
git diff --no-color "$BASE" -- src include arch >"$L/musl.patch"
echo "$(grep -c '^+++ ' "$L/musl.patch") files in libd/musl.patch"
