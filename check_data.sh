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

if ! command -v mysql &> /dev/null; then
    echo "⚠️  'mysql' command not found."
else
    # 1. 유저 기본 정보 (계정, 재화, 악명)
    echo ">> [1] Users (Account & Economy)"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT id, username, credits, dia, level, exp, infamy_level, infamy_points FROM users;" 2>/dev/null
    echo ""

    # 2. 성장 시스템 (하드웨어)
    echo ">> [2] Hardware (Growth)"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM user_hardware;" 2>/dev/null
    echo ""

    # 3. 메가코프 진행도
    echo ">> [3] MegaCorp Progress"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM user_megacorp;" 2>/dev/null
    echo ""

    # 4. 보유 툴 및 장착 상태
    echo ">> [4] Tools (Inventory & Equipped)"
    echo "   -- Inventory (Limit 5) --"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM user_tools LIMIT 5;" 2>/dev/null
    echo "   -- Equipped Slots --"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM user_equipped_tools;" 2>/dev/null
    echo ""

    # 5. 악명 스킬
    echo ">> [5] Infamy Skills"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM user_skills;" 2>/dev/null
    echo ""

    # 6. 일일 던전 (신규)
    echo ">> [6] Daily Dungeon Usage"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM user_daily_dungeon;" 2>/dev/null
    echo ""

    # 7. 크루(길드)
    echo ">> [7] Crews"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT * FROM crews;" 2>/dev/null
    echo ""

    # 8. 채팅 로그
    echo ">> [8] Chat Logs (Latest 5)"
    mysql -h $DB_HOST -u $DB_USER -p$DB_PASS -D $DB_NAME -e "SELECT id, nickname, message, created_at FROM chat_logs ORDER BY id DESC LIMIT 5;" 2>/dev/null
    echo ""
fi

# ==========================================
# 2. Redis 데이터 확인
# ==========================================
echo "========================================================"
echo "🚀 [Redis] Checking Cache Data..."
echo "========================================================"

if ! command -v redis-cli &> /dev/null; then
    echo "⚠️  'redis-cli' not found."
else
    # 모든 키 조회
    KEYS=$(redis-cli -h $REDIS_HOST -p $REDIS_PORT keys "*")

    if [ -z "$KEYS" ]; then
        echo "  (Redis is empty)"
    else
        for KEY in $KEYS; do
            TYPE=$(redis-cli -h $REDIS_HOST -p $REDIS_PORT type "$KEY")
            echo ">> Key: $KEY ($TYPE)"
            
            if [ "$TYPE" == "string" ]; then
                redis-cli -h $REDIS_HOST -p $REDIS_PORT get "$KEY"
            elif [ "$TYPE" == "list" ]; then
                redis-cli -h $REDIS_HOST -p $REDIS_PORT lrange "$KEY" 0 -1
            elif [ "$TYPE" == "set" ]; then
                redis-cli -h $REDIS_HOST -p $REDIS_PORT smembers "$KEY"
            elif [ "$TYPE" == "hash" ]; then
                redis-cli -h $REDIS_HOST -p $REDIS_PORT hgetall "$KEY"
            fi
            echo "-----------------------------------"
        done
    fi
fi

echo ""
echo "✅ Check Complete."