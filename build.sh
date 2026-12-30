#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
umask 077
bash hotspot/cc.sh
for table in acpi/default.asl acpi/wifi6.asl; do iasl "$table"; done
