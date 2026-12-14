#!/bin/sh
set -eu
cd "$(dirname -- "$0")/.."
make all examples
exec ./demo/run_demo.sh backtracking
