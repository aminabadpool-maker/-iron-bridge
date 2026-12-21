#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "$REPO"

LOG_FILE="${IB_CI_LOG:-${HOME}/.c5_last.log}"
mkdir -p "$(dirname "$LOG_FILE")"

export IB_STRESS=1
export IB_STRESS_THREADS="${IB_STRESS_THREADS:-4}"
export IB_STRESS_N="${IB_STRESS_N:-4096}"
export IB_STRESS_DIM="${IB_STRESS_DIM:-128}"
export IB_STRESS_ITERS="${IB_STRESS_ITERS:-16}"

run_stage() {
  local name="$1"
  shift
  local start_s end_s
  start_s="$(date +%s)"
  echo "==> [CI] ${name}"
  "$@"
  end_s="$(date +%s)"
  echo "<== [CI] ${name} OK ($((end_s - start_s))s)"
}

{
  run_stage "make clean" make clean
  run_stage "make check" make check
  run_stage "make stress (IB_STRESS=1)" make stress
  echo "CI_STATUS=OK"
} 2>&1 | tee "$LOG_FILE"
