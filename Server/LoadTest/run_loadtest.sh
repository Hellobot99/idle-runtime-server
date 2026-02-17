#!/bin/bash

HOST="${1:-43.200.53.27}"
PORT="${2:-7777}"
CLIENTS="${3:-100}"
DURATION="${4:-60}"
RAMP_UP="${5:-10}"
SCENARIO="${6:-normal}"

# dotnet SDK 설치 확인
if ! command -v dotnet &> /dev/null; then
    echo "[LoadTest] dotnet not found. Installing .NET SDK 8.0..."
    sudo apt-get update && sudo apt-get install -y dotnet-sdk-8.0
    if ! command -v dotnet &> /dev/null; then
        echo "[LoadTest] Failed to install dotnet. Please install manually."
        exit 1
    fi
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

dotnet run --project "$SCRIPT_DIR" -- \
  --host "$HOST" \
  --port "$PORT" \
  --clients "$CLIENTS" \
  --duration "$DURATION" \
  --ramp-up "$RAMP_UP" \
  --scenario "$SCENARIO"
