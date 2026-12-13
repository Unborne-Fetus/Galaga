#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
scratch="$(mktemp -d)"
trap 'rm -rf -- "$scratch"' EXIT
for spec in 'graphics-smoke:ARCADE GRAPHICS PASS' 'cabinet-smoke:CABINET PASS' 'smoke:GALAGA STUDY PASS'; do
  flag="${spec%%:*}"
  marker="${spec#*:}"
  log="$scratch/$flag.log"
  if ! XDG_DATA_HOME="$scratch/data" XDG_CONFIG_HOME="$scratch/config" \
      timeout 45 "${GODOT:-godot}" --headless --path "$root" -- "--$flag" >"$log" 2>&1 ||
    ! grep -qF "$marker" "$log" || grep -qE '^(SCRIPT )?ERROR:' "$log"; then
    cat "$log" >&2
    exit 1
  fi
  grep -F "$marker" "$log"
done
