#!/usr/bin/env bash
# Fast local checks. No SDK download, signing or car connection.
set -euo pipefail
cd "$(dirname "$0")/.."
./tools/test-sport.sh
python3 -B native/manager/test_package.py
python3 -B -m unittest discover -s tests/simulators
