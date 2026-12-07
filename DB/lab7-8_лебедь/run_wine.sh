#!/usr/bin/env bash
# Запуск Windows-приложения TaxAdmin на Linux через 64-битный Wine.
# На NixOS при необходимости автоматически используется nix-shell -p wine64.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"

if [ "${1:-}" = "--inside-nix" ]; then
    shift
    export TAXADMIN_INSIDE_NIX=1
fi

find_wine() {
    if ! command -v wine >/dev/null 2>&1; then
        return 1
    fi
    local candidate
    candidate="$(command -v wine)"
    if file -L "$candidate" 2>/dev/null | grep -q 'ELF 64-bit'; then
        printf '%s\n' "$candidate"
        return 0
    fi
    return 1
}

if ! WINE_BIN="$(find_wine)"; then
    if [ "${TAXADMIN_INSIDE_NIX:-0}" = "1" ]; then
        echo "Не найден 64-битный Wine в nix-shell. Установите wine64." >&2
        exit 1
    fi
    if ! command -v nix-shell >/dev/null 2>&1; then
        echo "Нужен 64-битный Wine. Установите wine64 или запустите через nix-shell." >&2
        exit 1
    fi
    printf -v forwarded '%q ' "$@"
    exec nix-shell -p wine64 --run \
        "cd '$ROOT' && TAXADMIN_INSIDE_NIX=1 ./run_wine.sh --inside-nix $forwarded"
fi

export WINEARCH=win64
export WINEPREFIX="${TAXADMIN_WINEPREFIX:-$ROOT/.wine64}"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-mscoree,mshtml=}"
export DISPLAY="${DISPLAY:-:0}"

# Локальный демонстрационный PostgreSQL.
if [ "${TAXADMIN_NO_DB:-0}" != "1" ]; then
    DB_READY=0
    if command -v psql >/dev/null 2>&1; then
        if PGPASSWORD="${TAXADMIN_PG_PASSWORD:-tax_admin}" \
            psql -h "${TAXADMIN_PG_HOST:-127.0.0.1}" \
                 -p "${TAXADMIN_PG_PORT:-55433}" \
                 -U "${TAXADMIN_PG_USER:-tax_admin}" \
                 -d "${TAXADMIN_PG_DB:-tax_administration}" \
                 -tAc 'SELECT 1' >/dev/null 2>&1; then
            DB_READY=1
        fi
    fi
    if [ "$DB_READY" != "1" ] && [ -x "$ROOT/db/start.sh" ]; then
        echo "Запуск локального PostgreSQL..."
        "$ROOT/db/start.sh" || echo "Предупреждение: PostgreSQL не запущен; откроется диалог подключения." >&2
    fi
fi

EXE="$ROOT/dist/TaxAdmin.exe"
if [ ! -f "$EXE" ]; then
    echo "Не найден $EXE. Сначала выполните ./build_win.sh." >&2
    exit 1
fi

if [ ! -d "$WINEPREFIX" ]; then
    echo "Инициализация Wine-префикса $WINEPREFIX ..."
    WINEPREFIX="$WINEPREFIX" "$(dirname "$WINE_BIN")/wineboot" -u >/dev/null 2>&1 || true
fi

exec "$WINE_BIN" "$EXE" "$@"
