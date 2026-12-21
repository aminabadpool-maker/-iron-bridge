#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "$REPO"

TARGET="tests/test_vec.c"
HEADER="include/ib_vec.h"

test -f "$TARGET"
test -f "$HEADER"

if grep -q "test_vec_edge_cases" "$TARGET"; then
  echo "SKIP: test_vec_edge_cases already present in $TARGET"
  exit 0
fi

BACKUP="${TARGET}.bak"
cp "$TARGET" "$BACKUP"
restore_on_err() {
  if [ -f "$BACKUP" ]; then
    mv -f "$BACKUP" "$TARGET"
  fi
}
trap 'restore_on_err' ERR
trap 'rm -f "$BACKUP"' EXIT

python3 - <<'PY'
from pathlib import Path

p = Path("tests/test_vec.c")
src = p.read_text()

edge_fn = '''
#include <assert.h>
#include <math.h>
#include <stddef.h>

static void test_vec_edge_cases(void) {
    const size_t dim = 4;
    const size_t n_vecs = 2;

    float zero_q[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float db[8] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f
    };
    float inv[2] = {0.0f, 0.0f};
    float sim = 0.0f;

    /* 1. بردار صفر در cosine و precompute_inv_norms */
    int rc_cos = ib_vec_cosine(zero_q, db, dim, &sim);
    assert(rc_cos == 0);
    assert(isfinite(sim));

    int rc_inv = ib_vec_precompute_inv_norms(db, n_vecs, dim, inv);
    assert(rc_inv == 0);
    assert(isfinite(inv[0]));
    assert(isfinite(inv[1]));

    /* 2. k بزرگ‌تر از n_vecs */
    ib_vec_hit_t hits_raw[6] = {0};
    ib_vec_hit_t hits_pre[6] = {0};
    int rc_k_raw = ib_vec_top_k_cosine(zero_q, db, n_vecs, dim, 6, hits_raw);
    int rc_k_pre = ib_vec_top_k_cosine_prenorm(zero_q, db, inv, n_vecs, dim, 6, hits_pre);
    assert(rc_k_raw == 0);
    assert(rc_k_pre == 0);
    for (size_t i = 0; i < n_vecs; ++i) {
        assert(isfinite(hits_raw[i].score));
        assert(isfinite(hits_pre[i].score));
    }

    /* 3. ورودی‌های NULL و ابعاد صفر */
    assert(ib_vec_cosine(NULL, db, dim, &sim) != 0);
    assert(ib_vec_cosine(zero_q, NULL, dim, &sim) != 0);
    assert(ib_vec_cosine(zero_q, db, dim, NULL) != 0);
    assert(ib_vec_cosine(zero_q, db, 0, &sim) != 0);

    assert(ib_vec_precompute_inv_norms(NULL, n_vecs, dim, inv) != 0);
    assert(ib_vec_precompute_inv_norms(db, n_vecs, dim, NULL) != 0);
    assert(ib_vec_precompute_inv_norms(db, 0, dim, inv) != 0);

    assert(ib_vec_top_k_cosine(NULL, db, n_vecs, dim, 1, hits_raw) != 0);
    assert(ib_vec_top_k_cosine(zero_q, NULL, n_vecs, dim, 1, hits_raw) != 0);
    assert(ib_vec_top_k_cosine(zero_q, db, n_vecs, dim, 1, NULL) != 0);
    assert(ib_vec_top_k_cosine(zero_q, db, 0, dim, 1, hits_raw) != 0);
}
'''

marker = "int main(void)"
idx = src.find(marker)
if idx == -1:
    raise SystemExit("Could not find int main(void) in tests/test_vec.c")

src = src[:idx] + edge_fn + "\n" + src[idx:]

ret_marker = "return 0;"
r_idx = src.rfind(ret_marker)
if r_idx == -1:
    raise SystemExit("Could not find return 0; in main()")

src = src[:r_idx] + "test_vec_edge_cases();\n    " + src[r_idx:]
p.write_text(src)
PY

echo "PATCHED: $TARGET"
make clean && make test && make smoke 2>&1 | tee ~/.c5_last.log
