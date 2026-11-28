#!/usr/bin/env bash
# Compatibility with lecture 0.6: HTTPS, pinned revisions, no shell/Git mutation.
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
if [[ $# != 1 ]]; then
  echo 'Usage: bash init.sh {nemu|abstract-machine|am-kernels|nanos-lite|navy-apps|fceux-am|all}' >&2
  exit 2
fi
./lab fetch "$1"
echo 'Sources ready. For direct make commands: eval "$(./lab env)"'
