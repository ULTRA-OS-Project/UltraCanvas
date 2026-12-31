#!/bin/bash
# Server/ChatCubeRelay/deploy/to-postgres.sh
# Moves the relay on this server from its database file (SQLite) to
# PostgreSQL - once, after update.sh installed 1.21.0 or later:
#
#   sudo deploy/to-postgres.sh
#
# It installs PostgreSQL when the server has none (Debian and Ubuntu: apt),
# makes the relay's own database there, stops the relay, carries everything
# over - every row is read back and compared -, writes the database's address
# into the settings and starts the relay again. People stay signed in; while
# it is stopped, about a minute for each million rows, ChatCube shows the
# relay as not reachable and sends what was written afterwards.
#
# When anything goes wrong the settings are put back and the relay runs on its
# file as before. The file is only read, never changed or deleted: once the
# relay has run on PostgreSQL for a while, delete it yourself.
#
# The relay is looked for where update.sh looks for it, and another layout is
# given the same way (CHATCUBE_RELAY_HOME, CHATCUBE_RELAY_ENV_FILE,
# CHATCUBE_RELAY_BACKUPS, CHATCUBE_RELAY_USER, CHATCUBE_RELAY_SERVICE,
# CHATCUBE_SYSTEMCTL, CHATCUBE_RUN_AS), and also:
#
#   CHATCUBE_RELAY_POSTGRES  (none)   the postgresql:// address of an empty database made
#                                     already, here or on another server: nothing is
#                                     installed and none is made
#
# Exit 0: the relay runs on PostgreSQL. Exit 1: it runs on its file.
#
# Version: 0.1.0
# Last Modified: 2026-12-31
# Author: UltraCanvas Framework / ULTRA OS
set -euo pipefail

home="${CHATCUBE_RELAY_HOME:-/home/chatcube-relay/ChatCubeRelay}"
user="${CHATCUBE_RELAY_USER:-chatcube-relay}"
service="${CHATCUBE_RELAY_SERVICE:-chatcube-relay}"
env_file="${CHATCUBE_RELAY_ENV_FILE:-/home/chatcube-relay/conf/.env}"
backups="${CHATCUBE_RELAY_BACKUPS:-/home/chatcube-relay/backups}"
systemctl="${CHATCUBE_SYSTEMCTL:-systemctl}"
run_as="${CHATCUBE_RUN_AS:-sudo -u $user}"
name=chatcube_relay
url="${CHATCUBE_RELAY_POSTGRES:-}"

say() { echo "to-postgres.sh: $*"; }
die() { echo "to-postgres.sh: $*" >&2; exit 1; }
admin() { (cd / && sudo -u postgres "$@"); }

# ---- what there is ---------------------------------------------------------------
[ -x "$home/.venv/bin/python" ] || die "no relay in $home - name its folder with CHATCUBE_RELAY_HOME"
[ -f "$env_file" ] || die "no settings in $env_file - name the file with CHATCUBE_RELAY_ENV_FILE"
[ -f "$home/chatcube_relay/transfer.py" ] ||
    die "the relay in $home cannot use PostgreSQL yet - it needs 1.21.0 or later: run update.sh first"
env_value() { sed -n "s/^$1=//p" "$env_file" | tail -1 | sed 's/^"\(.*\)"$/\1/'; }
db="$(env_value CHATCUBE_RELAY_DB)"; db="${db:-/home/chatcube-relay/data/relay.sqlite3}"
case "$db" in postgresql://*|postgres://*) say "the relay's settings name PostgreSQL already - nothing to do"; exit 0 ;; esac
[ -f "$db" ] || die "no database at $db - nothing was changed. The relay's settings are read from $env_file;\
 when they are in another file, name it with CHATCUBE_RELAY_ENV_FILE"
host="$(env_value CHATCUBE_RELAY_HOST)"; host="${host:-127.0.0.1}"
port="$(env_value CHATCUBE_RELAY_PORT)"; port="${port:-8790}"
[ "$host" = "0.0.0.0" ] && host=127.0.0.1
health="http://$host:$port/healthz"
running_on() { curl -fsS --max-time 3 "$health" 2>/dev/null | sed -n 's/.*"database" *: *"\([^"]*\)".*/\1/p'; }
wait_for() {        # the database the relay answers with ("" if none; one that does not run is given up after 10 s)
    local v="" down=0
    for _ in $(seq 1 240); do
        v=$(running_on || true)
        [ -n "$v" ] && break
        "$systemctl" is-active --quiet "$service" || down=$((down + 1))
        [ "$down" -lt 20 ] || break
        sleep 0.5
    done
    echo "$v"
}
[ "$(running_on || true)" = sqlite ] ||
    die "the relay at $health does not answer, or is older than 1.21.0 - run update.sh first. Nothing was changed"

# A copy of the file is made beside it, and the server needs up to three times
# its size, with its indexes and what it writes ahead.
size=$({ du -cb "$db" "$db-wal" 2>/dev/null || true; } | tail -1 | cut -f1)
room() { df -PB1 "$1" | awk 'NR==2 {print $4}'; }
[ "$(room "$(dirname "$db")")" -gt "$size" ] || die "not enough room beside $db for a copy of it"
[ -n "$url" ] || [ "$(room /var/lib)" -gt $((size * 4)) ] || die "not enough room in /var/lib: $((size * 4 / 1000000)) MB are needed"

# ---- PostgreSQL, and the relay's database on it ------------------------------------
made=0
if [ -z "$url" ]; then
    [ "$(id -u)" = 0 ] || die "run it with sudo"
    socket=/var/run/postgresql
    if [ ! -S "$socket/.s.PGSQL.5432" ]; then
        command -v apt-get >/dev/null || die "no PostgreSQL runs here, and there is no apt-get to install it with -\
 install it, or name a database with CHATCUBE_RELAY_POSTGRES"
        say "installing PostgreSQL"
        apt-get update -q && DEBIAN_FRONTEND=noninteractive apt-get install -y -q postgresql ||
            die "PostgreSQL could not be installed. The relay was not touched"
        "$systemctl" enable --now postgresql || true
        for _ in $(seq 1 60); do [ -S "$socket/.s.PGSQL.5432" ] && break; sleep 0.5; done
    fi
    [ -S "$socket/.s.PGSQL.5432" ] || die "PostgreSQL does not run on port 5432 here. The relay was not touched"
    # Its login is the system user's own (no password: "peer").
    [ "$(admin psql -qAtc "SELECT 1 FROM pg_roles WHERE rolname='$user'")" = 1 ] ||
        admin psql -qc "CREATE ROLE \"$user\" LOGIN"
    if [ "$(admin psql -qAtc "SELECT 1 FROM pg_database WHERE datname='$name'")" != 1 ]; then
        # C.UTF-8: any language's text, in an order no system update changes.
        admin psql -qc "CREATE DATABASE $name OWNER \"$user\" ENCODING 'UTF8' LOCALE 'C.UTF-8' TEMPLATE template0"
        made=1
    fi
    url="postgresql:///$name?host=$socket"
fi

# ---- the move ----------------------------------------------------------------------
kept="$backups/$(date -u +%Y%m%d-%H%M%S)-before-postgres"
mkdir -p "$backups"
install -m 700 -d "$kept"
cp -p "$env_file" "$kept/settings"

back() {
    trap - ERR INT TERM
    say "going back to the file: $1" >&2
    "$systemctl" stop "$service" || true
    cat "$kept/settings" > "$env_file"
    "$systemctl" start "$service" || true
    [ "$made" = 1 ] && admin psql -qc "DROP DATABASE $name" || true
    local on
    on=$(wait_for)
    say "the relay answers, on: ${on:-nothing - look at journalctl -u $service}" >&2
    exit 1
}
trap 'back "a step failed"' ERR
trap 'back "interrupted"' INT TERM

say "stopping the relay; its data goes from $db to PostgreSQL"
"$systemctl" stop "$service"
(cd "$home" && $run_as "$home/.venv/bin/python" -m chatcube_relay.transfer "$db" "$url") ||
    back "the data could not be carried over"

# The address in the settings, the old line kept beside it as a comment.
{
    sed 's/^CHATCUBE_RELAY_DB=/#&/' "$kept/settings"
    echo "# The relay's data is on PostgreSQL since $(date -u +%Y-%m-%d) (deploy/to-postgres.sh)."
    echo "CHATCUBE_RELAY_DB=$url"
} > "$kept/settings.new"
cat "$kept/settings.new" > "$env_file"       # (into the same file: its owner and rights stay)
rm "$kept/settings.new"

"$systemctl" start "$service"
on=$(wait_for)
[ "$on" = postgresql ] || back "the relay answered '${on:-nothing}'"
trap - ERR INT TERM
say "the relay runs on PostgreSQL. Its settings as they were: $kept/settings"
say "its old file is still at $db - keep it for a while, then delete it"
