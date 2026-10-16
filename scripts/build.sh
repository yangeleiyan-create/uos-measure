#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
audit="$root/.agents/skills/uos-design/scripts/audit_uos_qml.sh"
if [[ ! -f "$audit" ]]; then
  echo "缺少项目设计审查脚本，请按 docs/skill-source.md 恢复 skill。" >&2
  exit 1
fi
bash "$audit" "$root"
cmake -S "$root" -B "$root/build"
cmake --build "$root/build" -j4
