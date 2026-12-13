#!/bin/bash
# Install the newest RPM on a device/emulator over SSH and start the app.
# Usage: DEVICE=sailfish.usb scripts/deploy.sh [aarch64|armv7hl|i486]
set -euo pipefail
cd "$(dirname "$0")/.."

DEVICE=${DEVICE:-defaultuser@sailfish.local}
ARCH=${1:-aarch64}
RPM=$(ls -t RPMS/harbour-reisplanner-*."${ARCH}".rpm | grep -v debug | head -1)

scp "$RPM" "$DEVICE":/tmp/
# Stop running instances (invoker, sailjail/firejail and the app); the [h]
# keeps pkill from matching the remote shell running this command.
ssh "$DEVICE" "pkill -f '[h]arbour-reisplanner' || true"
# --force: reinstall the same version and replace older/newer builds.
# -t: devel-su asks for the developer mode password.
ssh -t "$DEVICE" "devel-su rpm -Uvh --force /tmp/$(basename "$RPM")"
echo "Installed $(basename "$RPM"). Logs: ssh $DEVICE 'journalctl -f | grep harbour-reisplanner'"
ssh "$DEVICE" 'nohup harbour-reisplanner >/dev/null 2>&1 &'
