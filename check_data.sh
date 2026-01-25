#!/bin/bash

# ==========================================
# 환경 설정
# ==========================================
DB_HOST="db"
DB_USER="root"
DB_PASS="MyHardPassword123!@#"
DB_NAME="game_db"

REDIS_HOST="redis"
REDIS_PORT="6379"

# ==========================================
# 1. MySQL 데이터 확인
# ==========================================
echo "========================================================"
echo "📊 [MySQL] Checking Game Data..."
echo "========================================================"

# mysql 명령어가 있는지 확인
if ! command -v mysql &> /dev/null; then
    echo "⚠️  'mysql' command not found. (sudo apt-get install default-mysql-client)"
else
    # 1. 유저 테이블
    echo ">> Table: users (Account Info)"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM users;" 2>/dev/null
    if [ $? -ne 0 ]; then echo "   (Connection failed or table missing)"; fi
    echo ""

    # 2. 하드웨어 정보
    echo ">> Table: user_hardware (Growth System)"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM user_hardware;" 2>/dev/null
    echo ""

    # [NEW] 3. 크루(길드) 정보 추가됨
    echo ">> Table: crews (Guild Info)"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM crews;" 2>/dev/null
    echo ""

    # 4. 채팅 로그 (최신 10개)
    echo ">> Table: chat_logs (Logs - Latest 10)"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM chat_logs ORDER BY id DESC LIMIT 10;" 2>/dev/null
    echo ""
fi

# ==========================================
# 2. Redis 데이터 확인
# ==========================================
echo "========================================================"
echo "🚀 [Redis] Checking Cache Data..."
echo "========================================================"

# redis-cli 명령어가 있는지 확인
if ! command -v redis-cli &> /dev/null; then
    echo "❌ Error: 'redis-cli' not found. Please install it:"
    echo "   sudo apt-get update && sudo apt-get install redis-tools"
    exit 1
fi

# 모든 키 조회
KEYS=$(redis-cli -h $REDIS_HOST -p $REDIS_PORT keys "*")

if [ -z "$KEYS" ]; then
    echo "  (Redis is empty)"
else
    # 각 키 순회 및 조회
    for KEY in $KEYS; do
        TYPE=$(redis-cli -h $REDIS_HOST -p $REDIS_PORT type "$KEY")
        echo ">> Key: $KEY ($TYPE)"
        
        if [ "$TYPE" == "string" ]; then
            # 단순 문자열
            redis-cli -h $REDIS_HOST -p $REDIS_PORT get "$KEY"
        elif [ "$TYPE" == "list" ]; then
            # 리스트 (모든 요소 출력)
            redis-cli -h $REDIS_HOST -p $REDIS_PORT lrange "$KEY" 0 -1
        elif [ "$TYPE" == "set" ]; then
            # 셋
            redis-cli -h $REDIS_HOST -p $REDIS_PORT smembers "$KEY"
        elif [ "$TYPE" == "hash" ]; then
            # 해시
            redis-cli -h $REDIS_HOST -p $REDIS_PORT hgetall "$KEY"
        fi
        echo "-----------------------------------"
    done
fi

echo ""
echo "✅ Check Complete."