#!/usr/bin/env bash
# scripts/ci-macos-databases.sh - PostgreSQL, MySQL and MongoDB servers for the
# database tests of a macOS CI job, whose runner image has none.
#
# PostgreSQL and MySQL are Homebrew's, MongoDB is its own release, pinned by
# version and SHA-256 below. Each gets a data folder of its own under
# RUNNER_TEMP and listens on 127.0.0.1 alone, at its usual port. PostgreSQL's
# user is `postgres` with the password in PGPASSWORD, MySQL's `root` without
# one; both have an empty UTF-8 database ultradb_ci and offer TLS with a
# certificate made on the spot. MongoDB has no accounts (the tests make theirs).
#
# The script returns once all three accept a connection, and leaves them
# running: the runner ends with its job.
#
# Usage:
#   PGPASSWORD=... scripts/ci-macos-databases.sh

set -euo pipefail

POSTGRESQL=postgresql@18
MYSQL=mysql@9.7
MONGODB_VERSION=9.0.9
MONGODB_SHA256=7d56e21e2f1bc5557baac54baeb77ee43886f4201dff68a7f202178b67145a7c

if [ "$(uname -s)" != "Darwin" ]; then
    echo "ci-macos-databases: this starts servers on macOS only" >&2
    exit 1
fi
: "${PGPASSWORD:?ci-macos-databases: set PGPASSWORD to the password PostgreSQL is to have}"

work="${RUNNER_TEMP:-${TMPDIR:-/tmp}}/databases"
mkdir -p "$work"

# As in ci-macos-tools.sh: install what is missing and touch nothing else.
export HOMEBREW_NO_INSTALL_UPGRADE=1
export HOMEBREW_NO_INSTALLED_DEPENDENTS_CHECK=1
export HOMEBREW_NO_INSTALL_CLEANUP=1

# wait_for NAME LOG COMMAND... - until the command succeeds, for a minute; then
# what it said last and the end of the server's log are shown, and the step fails.
wait_for() {
    local name="$1" log="$2" i said
    shift 2
    for ((i = 0; i < 60; i++)); do
        if said=$("$@" 2>&1); then
            echo "$name is ready"
            return 0
        fi
        sleep 1
    done
    echo "::error::ci-macos-databases: $name does not answer: $said" >&2
    tail -n 30 "$log" >&2
    return 1
}

# The two downloads do not wait for each other.
mongodb="mongodb-macos-arm64-$MONGODB_VERSION"
curl -fsSL --connect-timeout 20 --retry 5 --retry-all-errors --retry-delay 10 \
    -o "$work/mongodb.tgz" "https://fastdl.mongodb.org/osx/$mongodb.tgz" &
download=$!
brew install "$POSTGRESQL" "$MYSQL"
wait "$download"
echo "$MONGODB_SHA256  $work/mongodb.tgz" | shasum -a 256 -c -
mkdir -p "$work/mongodb"
tar -xzf "$work/mongodb.tgz" -C "$work/mongodb" --strip-components 1

pg="$(brew --prefix "$POSTGRESQL")/bin"
data="$work/postgresql"
printf '%s\n' "$PGPASSWORD" > "$work/pgpass"
"$pg/initdb" -D "$data" -U postgres -A scram-sha-256 --pwfile="$work/pgpass" -E UTF8 --locale=C > /dev/null
rm "$work/pgpass"
openssl req -new -x509 -nodes -days 2 -subj /CN=localhost -out "$data/server.crt" -keyout "$data/server.key" 2>/dev/null
chmod 600 "$data/server.key"
printf '%s\n' "listen_addresses = '127.0.0.1'" "port = 5432" "ssl = on" \
    "unix_socket_directories = ''" >> "$data/postgresql.conf"
# Without a locale in the environment macOS starts threads to ask for one, and
# the server refuses to run ("postmaster became multithreaded during startup").
LC_ALL=en_US.UTF-8 "$pg/pg_ctl" -D "$data" -l "$work/postgresql.log" -w start > /dev/null || { tail -n 30 "$work/postgresql.log" >&2; exit 1; }
"$pg/createdb" -h 127.0.0.1 -U postgres -T template0 -E UTF8 --locale=C ultradb_ci
echo "PostgreSQL is ready"

my="$(brew --prefix "$MYSQL")/bin"
mysql_options=(--no-defaults "--datadir=$work/mysql" "--log-error=$work/mysql.log")
"$my/mysqld" "${mysql_options[@]}" --initialize-insecure || { tail -n 30 "$work/mysql.log" >&2; exit 1; }
nohup "$my/mysqld" "${mysql_options[@]}" --port=3306 --bind-address=127.0.0.1 --mysqlx=OFF \
    "--socket=$work/mysql.sock" > /dev/null 2>&1 &
mysql_login=("$my/mysql" --no-defaults -h 127.0.0.1 -P 3306 -u root)
wait_for MySQL "$work/mysql.log" "${mysql_login[@]}" -e 'SELECT 1'
"${mysql_login[@]}" -e 'CREATE DATABASE ultradb_ci'

mkdir -p "$work/mongodb-data"
nohup "$work/mongodb/bin/mongod" --dbpath "$work/mongodb-data" --port 27017 --bind_ip 127.0.0.1 \
    --nounixsocket > "$work/mongodb.log" 2>&1 &
wait_for MongoDB "$work/mongodb.log" nc -z 127.0.0.1 27017

"$pg/postgres" --version
"$my/mysqld" --version
"$work/mongodb/bin/mongod" --version | head -n 1
