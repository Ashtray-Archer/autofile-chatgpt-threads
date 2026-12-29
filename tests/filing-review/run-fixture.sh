#!/bin/sh
# Run from the pinned autofile-chatgpt-threads checkout with source-qualified ICK.
set -eu
: "${ICK:?Set ICK to the qualified compiler executable}"
cd "$(dirname "$0")/../.."
umask 077
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
"$ICK" -fno-link-libatomic -std=c11 -O2 -Wall -Wextra -Werror -pedantic \
  -Isrc -Ifiling-review src/autofile_api.c src/af_json.c filing-review/snapshot.c \
  tests/filing-review/fixture_snapshot.c -o "$work/fixture"
"$work/fixture" > "$work/snapshot.json"
FILING_FIXTURE_SNAPSHOT="$work/snapshot.json" python3 tests/filing-review/test_assign.py
