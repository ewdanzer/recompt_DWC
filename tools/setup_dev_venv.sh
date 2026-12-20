#!/usr/bin/env bash
# Python environment for the development tests (.venv, git-ignored): unicorn for the recompiler's difftest.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
/usr/bin/python3.12 -m venv "$ROOT/.venv"
"$ROOT/.venv/bin/python" -m pip install --quiet --upgrade pip
"$ROOT/.venv/bin/python" -m pip install --quiet -r "$ROOT/tools/requirements-dev.txt"
"$ROOT/.venv/bin/python" -c "import unicorn; print('unicorn', unicorn.__version__)"
