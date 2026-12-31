#!/bin/sh
# Server/ChatCubeRelay/deploy/moderate.sh
# Reads the reports the relay was sent and decides about them - with the
# settings the service runs with (/etc/chatcube-relay.env) and as its user:
#
#   sudo deploy/moderate.sh reports
#   sudo deploy/moderate.sh show R-ABCDEFGH
#   sudo deploy/moderate.sh block <ID> --why "..."
#
# README.md, "Reports, and what the operator does about them", has the rest.
# Another layout than chatcube-relay.service's is given as update.sh takes it.
set -eu
home="${CHATCUBE_RELAY_HOME:-/opt/chatcube-relay}"
user="${CHATCUBE_RELAY_USER:-chatcube-relay}"
env_file="${CHATCUBE_RELAY_ENV_FILE:-/etc/chatcube-relay.env}"

# systemd reads the file, exactly as it does for the service.
exec systemd-run --quiet --pipe --wait --collect \
    --property="User=$user" \
    --property="EnvironmentFile=$env_file" \
    --property="WorkingDirectory=$home" \
    "$home/.venv/bin/python" -m chatcube_relay.moderate "$@"
