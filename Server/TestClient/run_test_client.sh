#!/bin/bash

# 에러 발생 시 중단
set -e

# 스크립트가 있는 위치 기준으로 TestClient 경로 설정
SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )"
CLIENT_DIR="$SCRIPT_DIR"

echo "========================================"
echo "🚀 Starting TestClient..."
echo "========================================"

# TestClient 디렉토리 존재 확인
if [ ! -d "$CLIENT_DIR" ]; then
    echo "❌ Error: Cannot find directory '$CLIENT_DIR'"
    exit 1
fi

cd "$CLIENT_DIR"

# (선택) 이전 빌드 정리 - 필요 없으면 주석 처리
# echo "🧹 Cleaning..."
# dotnet clean

# 패키지 복원 및 실행
echo "📦 Building and Running..."
dotnet run