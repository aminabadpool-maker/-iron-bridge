#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "${SCRIPT_DIR}/.." && pwd)"
TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/ib_ext_smoke.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT

cd "$REPO"
test -f include/ib_arena.h && test -f include/ib_vec.h
test -f build/rel/ib_arena.o && test -f build/rel/ib_vec.o

cat > "${TMP_DIR}/ext_check.c" <<'CEOF'
#include "ib_arena.h"
#include "ib_vec.h"
#include <stddef.h>

int main(void) {
  unsigned char buf[4096];
  ib_arena_t arena = {0};
  if (ib_arena_init(&arena, buf, sizeof(buf)) != 0) {
    return 1;
  }
  const float a[3] = {1.0f, 2.0f, 3.0f};
  const float b[3] = {1.0f, 2.0f, 3.0f};
  float sim = 0.0f;
  int rc = ib_vec_cosine(a, b, 3, &sim);
  ib_arena_reset(&arena);
  if (rc != 0) {
    return 2;
  }
  return (sim > 0.999f && sim < 1.001f) ? 0 : 3;
}
CEOF

cc -Wall -Wextra -Werror -std=c11 -Iinclude "${TMP_DIR}/ext_check.c" \
   build/rel/ib_arena.o build/rel/ib_vec.o -lm -o "${TMP_DIR}/ext_check"
"${TMP_DIR}/ext_check"
echo "EXT_SMOKE=OK"
