#!/bin/sh
# Emulator-Tests: sh tests/test.sh   (wie build.sh, dazu die Python-Pakete
# unicorn, pillow und cryptography). Bilder landen in out/test.
set -eu
cd "$(dirname "$0")/.."; mkdir -p out/test
CDEFS=-dTEST TESTDIR=out/test sh build.sh >/dev/null
python3 tests/run_tests.py out/test/de.com out/test/de.map out/test/bilder out/test/en.com out/test/en.map
