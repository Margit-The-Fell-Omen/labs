#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DATA_DIR="${VIDEO_RENTAL_PGDATA:-$ROOT/data/pgdata}"
PORT="${VIDEO_RENTAL_PG_PORT:-55432}"
DB="${VIDEO_RENTAL_PG_DB:-video_rental}"
DB_USER="${VIDEO_RENTAL_PG_USER:-video_rental}"
DB_PASSWORD="${VIDEO_RENTAL_PG_PASSWORD:-video_rental}"
LOG_FILE="$ROOT/data/postgres.log"

# На NixOS профиль PostgreSQL может не содержать каталог share для initdb.
# В этом случае автоматически используем пакет из nix-shell.
if [ ! -d "$DATA_DIR" ] && [ -z "${IN_NIX_SHELL:-}" ] && command -v nix-shell >/dev/null 2>&1; then
    exec nix-shell -p postgresql_16 --run "cd '$ROOT' && ./db/start.sh"
fi

for command in initdb pg_ctl psql createdb; do
    if ! command -v "$command" >/dev/null 2>&1; then
        echo "Не найдена команда $command. Установите PostgreSQL или запустите скрипт через nix-shell." >&2
        exit 1
    fi
done

mkdir -p "$ROOT/data"

if [ ! -d "$DATA_DIR" ]; then
    echo "Инициализация локального кластера PostgreSQL в $DATA_DIR..."
    initdb -D "$DATA_DIR" -U postgres --auth=trust --encoding=UTF8 --locale=C.UTF-8
fi

if ! pg_ctl -D "$DATA_DIR" status >/dev/null 2>&1; then
    echo "Запуск PostgreSQL на порту $PORT..."
    pg_ctl -D "$DATA_DIR" -l "$LOG_FILE" -o "-p $PORT -k /tmp" start >/dev/null 2>&1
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
        -c "CREATE ROLE \"$DB_USER\" LOGIN PASSWORD '$DB_PASSWORD'"
fi

if ! psql -h 127.0.0.1 -p "$PORT" -U postgres -d postgres -tAc \
        "SELECT 1 FROM pg_database WHERE datname = '$DB'" | grep -q 1; then
    createdb -h 127.0.0.1 -p "$PORT" -U postgres -O "$DB_USER" "$DB"
fi

echo "PostgreSQL готов: 127.0.0.1:$PORT/$DB (пользователь $DB_USER)."
echo "Схема и демонстрационные данные будут созданы приложением при первом подключении."
echo "Запуск приложения: ./run.sh"
