#!/usr/bin/env bash
# Seam 2 gate (spec #11, issue #17): runs `esphome config` on every reference
# YAML under components/duo_bridge/ so schema, id, and entity regressions
# fail at build time. ESPHome binary: $ESPHOME_BIN, else `esphome` on PATH.
#
#   tests/validate-yamls.sh            # all reference YAMLs
#   ESPHOME_BIN=/path/to/esphome ...   # explicit binary
set -euo pipefail
cd "$(dirname "$0")/.."

ESPHOME="${ESPHOME_BIN:-esphome}"
if ! command -v "$ESPHOME" >/dev/null 2>&1; then
  echo "esphome not found (set ESPHOME_BIN or install esphome==2026.12.2)" >&2
  exit 1
fi

rc=0
shopt -s nullglob
for yaml in components/duo_bridge/*.yaml; do
  echo "== esphome config $yaml"
  if ! "$ESPHOME" config "$yaml" >/dev/null; then
    rc=1
  fi
done
if [ "$rc" -eq 0 ]; then
  echo "All reference YAMLs are config-valid."
fi
exit "$rc"
