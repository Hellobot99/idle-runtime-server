#!/bin/bash
#1. 패킷 생성 (실패하면 멈춤)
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
./Server/build/GameServer