#!/usr/bin/env bash
# Checks a folder of downloaded release files against the SHA256SUMS in it, and refuses a file
# the sums do not name.
#
#     tools/check_sums.sh DIR
#
# `sha256sum --check --ignore-missing` verifies the files the list names that are present; a file
# the list does not name is never looked at, so a package attached to a release by hand, after the
# sums were made, went into the signed repositories unchecked. Here every file of the folder must
# be named, and each name must match its sum.
set -euo pipefail

dir=${1:?usage: check_sums.sh DIR}
cd "$dir"
[[ -f SHA256SUMS ]] || { echo "check_sums: no SHA256SUMS in $dir" >&2; exit 1; }

checked=0
for file in *; do
    [[ "$file" != SHA256SUMS ]] || continue
    # Text mode: `<hash>  <name>`; a binary-mode `*` before the name is allowed.
    awk -v name="$file" '{ sub(/^\*/, "", $2) } $2 == name { found = 1 } END { exit !found }' SHA256SUMS \
        || { echo "check_sums: $file is not in SHA256SUMS" >&2; exit 1; }
    checked=$((checked + 1))
done
(( checked > 0 )) || { echo "check_sums: nothing to check beside SHA256SUMS in $dir" >&2; exit 1; }
sha256sum --check --ignore-missing --strict SHA256SUMS
