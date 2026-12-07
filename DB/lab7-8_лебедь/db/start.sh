#!/usr/bin/env bash
# Запуск локального демонстрационного кластера PostgreSQL.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DATA_DIR="${TAXADMIN_PGDATA:-$ROOT/data/pgdata}"
PORT="${TAXADMIN_PG_PORT:-55433}"
DB="${TAXADMIN_PG_DB:-tax_administration}"
DB_USER="${TAXADMIN_PG_USER:-tax_admin}"
DB_PASSWORD="${TAXADMIN_PG_PASSWORD:-tax_admin}"
LOG_FILE="$ROOT/data/postgres.log"

# В NixOS системный профиль может содержать только клиентские утилиты.
# Для сервера нужен каталог share, поэтому при необходимости используем nix-shell.
if [ -z "${IN_NIX_SHELL:-}" ] && command -v nix-shell >/dev/null 2>&1; then
    INITDB_BIN="$(command -v initdb || true)"
    if [ -n "$INITDB_BIN" ] && [ ! -d "$(dirname "$INITDB_BIN")/../share/postgresql" ]; then
        exec nix-shell -p postgresql_16 --run "cd '$ROOT' && ./db/start.sh"
    fi
fi

for command in initdb pg_ctl psql createdb; do
    if ! command -v "$command" >/dev/null 2>&1; then
        echo "Не найдена команда $command. Установите PostgreSQL 16." >&2
        exit 1
    fi
done

mkdir -p "$ROOT/data"

if [ ! -d "$DATA_DIR" ]; then
    echo "Инициализация кластера PostgreSQL в $DATA_DIR ..."
    initdb -D "$DATA_DIR" -U postgres --auth=trust --encoding=UTF8 --locale=C.UTF-8 >/dev/null
fi

if ! pg_ctl -D "$DATA_DIR" status >/dev/null 2>&1; then
    echo "Запуск PostgreSQL на порту $PORT ..."
    pg_ctl -D "$DATA_DIR" -l "$LOG_FILE" -o "-p $PORT -k /tmp" start >/dev/null
fi

for _ in $(seq 1 50); do
    if psql -h 127.0.0.1 -p "$PORT" -U postgres -d postgres -tAc "SELECT 1" >/dev/null 2>&1; then
        break
    fi
    sleep 0.2
done

if ! psql -h 127.0.0.1 -p "$PORT" -U postgres -d postgres -tAc \
        "SELECT 1 FROM pg_roles WHERE rolname = '$DB_USER'" | grep -q 1; then
    psql -h 127.0.0.1 -p "$PORT" -U postgres -d postgres -v ON_ERROR_STOP=1 \
        -c "CREATE ROLE \"$DB_USER\" LOGIN PASSWORD '$DB_PASSWORD'" >/dev/null
fi

if ! psql -h 127.0.0.1 -p "$PORT" -U postgres -d postgres -tAc \
        "SELECT 1 FROM pg_database WHERE datname = '$DB'" | grep -q 1; then
    createdb -h 127.0.0.1 -p "$PORT" -U postgres -O "$DB_USER" "$DB"
fi

psql -h 127.0.0.1 -p "$PORT" -U "$DB_USER" -d "$DB" -v ON_ERROR_STOP=1 \
    -f "$ROOT/db/schema.sql" >/dev/null

if ! psql -h 127.0.0.1 -p "$PORT" -U "$DB_USER" -d "$DB" -tAc \
        "SELECT COUNT(*) FROM tax_administration.taxpayers" | grep -qE '^[1-9]'; then
    psql -h 127.0.0.1 -p "$PORT" -U "$DB_USER" -d "$DB" -v ON_ERROR_STOP=1 \
        -f "$ROOT/db/seed.sql" >/dev/null
    echo "Демонстрационные данные загружены."
fi

echo "PostgreSQL готов: 127.0.0.1:$PORT/$DB (пользователь $DB_USER, пароль $DB_PASSWORD)."
