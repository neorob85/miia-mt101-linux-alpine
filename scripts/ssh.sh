#!/bin/bash
# SSH to the tablet. Usage: ssh.sh [command]
#   SSH_ID=~/.ssh/other      private key to use
#   TABLET_IP=192.168.x.y    over Wi-Fi instead of the USB cable
. "$(dirname "$0")/common.sh"
O=(-o ConnectTimeout=5)
[ -z "${SSH_ID:-}" ] || O+=(-i "$SSH_ID" -o IdentitiesOnly=yes)
# on the direct USB cable the host key is not checked
[ "$TABLET_IP" != "$USB_IP" ] || O+=(-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR)
exec ssh "${O[@]}" "root@$TABLET_IP" "$@"
