#!/usr/bin/env bash
# Остановка локального демонстрационного кластера PostgreSQL.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DATA_DIR="${TAXADMIN_PGDATA:-$ROOT/data/pgdata}"

if [ -d "$DATA_DIR" ] && pg_ctl -D "$DATA_DIR" status >/dev/null 2>&1; then
    pg_ctl -D "$DATA_DIR" stop -m fast >/dev/null
    echo "PostgreSQL остановлен."
else
    echo "Кластер не запущен."
fi
