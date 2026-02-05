#!/bin/bash

HOST="${1:-127.0.0.1}"
PORT="${2:-7777}"
CLIENTS="${3:-100}"
DURATION="${4:-60}"
RAMP_UP="${5:-10}"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

dotnet run --project "$SCRIPT_DIR" -- \
  --host "$HOST" \
  --port "$PORT" \
  --clients "$CLIENTS" \
  --duration "$DURATION" \
  --ramp-up "$RAMP_UP"
