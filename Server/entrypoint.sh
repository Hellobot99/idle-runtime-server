#!/bin/bash
set -e

echo "[Entrypoint] Running schema update..."
mysql -h db -uroot -p'MyHardPassword123!@#' game_db < /app/update_schema.sh 2>&1 || echo "[Entrypoint] Schema update failed (may be first run)"
echo "[Entrypoint] Schema update done. Starting GameServer..."

exec ./GameServer
