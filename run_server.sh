#!/bin/bash

# 0. DB 스키마 업데이트 (가장 먼저 실행)
echo "🔄 [0/3] Checking Database Schema..."
if [ -f "./update_schema.sh" ]; then
    ./update_schema.sh
    if [ $? -ne 0 ]; then 
        echo "❌ DB Update Failed! Check container or password."
        exit 1
    fi
else
    echo "⚠️  Warning: update_schema.sh not found. Skipping DB check."
fi
echo ""

# 1. 패킷 생성 (실패하면 멈춤)
echo "📦 [1/3] Generating Protobuf..."
make proto
if [ $? -ne 0 ]; then echo "❌ Proto Error!"; exit 1; fi

# 2. 서버 빌드 (실패하면 멈춤)
echo "🔨 [2/3] Building Server..."
make server-build
if [ $? -ne 0 ]; then echo "❌ Build Error!"; exit 1; fi

# 3. 서버 실행
echo "🚀 [3/3] Starting GameServer..."
echo "--------------------------------"

# 빌드된 바이너리 실행 (경로가 상황에 따라 다를 수 있으니 확인)
if [ -f "./Server/build/GameServer" ]; then
    ./Server/build/GameServer
elif [ -f "./build/GameServer" ]; then
    ./build/GameServer
else
    echo "❌ Error: GameServer binary not found!"
    exit 1
fi