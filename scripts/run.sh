#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
# SSH shells may lack the desktop session's input-method configuration.
# Inherit only the relevant values; never evaluate shell code from the session.
while IFS='=' read -r name value; do
    case "$name" in
        DISPLAY|XAUTHORITY|DBUS_SESSION_BUS_ADDRESS|QT_IM_MODULE|XMODIFIERS)
            if [[ -z "${!name:-}" ]]; then export "$name=$value"; fi
            ;;
    esac
done < <(systemctl --user show-environment 2>/dev/null || true)
exec "$root/build/uos-measure" "$@"
