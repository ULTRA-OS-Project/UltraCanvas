#!/bin/sh
# Server/ChatCubeRelay/deploy/moderate.sh
# Reads the reports the relay was sent and decides about them - with the
# settings the service runs with and as its user:
#
#   sudo deploy/moderate.sh reports
#   sudo deploy/moderate.sh show R-ABCDEFGH
#   sudo deploy/moderate.sh block <ID> --why "..."
#
# README.md, "Reports, and what the operator does about them", has the rest.
# The relay is looked for where update.sh looks for it; another layout is given
# with the same settings (CHATCUBE_RELAY_HOME, CHATCUBE_RELAY_ENV_FILE, ...).
set -eu
home="${CHATCUBE_RELAY_HOME:-/home/chatcube-relay/ChatCubeRelay}"
user="${CHATCUBE_RELAY_USER:-chatcube-relay}"
env_file="${CHATCUBE_RELAY_ENV_FILE:-/home/chatcube-relay/conf/.env}"
[ -x "$home/.venv/bin/python" ] || { echo "moderate.sh: no relay in $home - name its folder with CHATCUBE_RELAY_HOME" >&2; exit 1; }
[ -f "$env_file" ] || { echo "moderate.sh: no settings in $env_file - name the file with CHATCUBE_RELAY_ENV_FILE" >&2; exit 1; }

# systemd reads the file, exactly as it does for the service.
exec systemd-run --quiet --pipe --wait --collect \
    --property="User=$user" \
    --property="EnvironmentFile=$env_file" \
    --property="WorkingDirectory=$home" \
    "$home/.venv/bin/python" -m chatcube_relay.moderate "$@"
