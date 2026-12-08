#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
make -s build/csim
python3 experiments/replay.py
python3 -B experiments/sweep.py
python3 -B experiments/amat.py
