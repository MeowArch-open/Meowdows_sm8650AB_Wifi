#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
umask 077
bash hot114/cc.sh
if [[ -f net80/pci.asl ]]; then
    for d in net80 hot113; do (cd "$d"; iasl pci.asl); done
fi
if [[ ${1:-} == --diagnostic ]]; then
    bash net52/build.sh
    bash net59/build.sh
fi
