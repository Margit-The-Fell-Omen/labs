#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DATA_DIR="${VIDEO_RENTAL_PGDATA:-$ROOT/data/pgdata}"

if [ ! -d "$DATA_DIR" ]; then
    echo "Кластер $DATA_DIR не найден."
    exit 0
fi

if pg_ctl -D "$DATA_DIR" status >/dev/null 2>&1; then
    pg_ctl -D "$DATA_DIR" stop
else
    echo "PostgreSQL уже остановлен."
fi
