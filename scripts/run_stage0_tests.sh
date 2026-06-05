#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
KNOWN_ISSUES_MODE="${KNOWN_ISSUES_MODE:-require-pass}"

cmake -S "$REPO_ROOT" -B "$BUILD_DIR" -G "Unix Makefiles" -DBUILD_TESTING=ON
cmake --build "$BUILD_DIR"
ctest --test-dir "$BUILD_DIR" --output-on-failure
bash "$SCRIPT_DIR/known-issues/run_known_issue_tests.sh" "$KNOWN_ISSUES_MODE"

echo "Baseline and tracked issue checks passed."
