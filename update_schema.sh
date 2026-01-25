#!/bin/bash

# ==========================================
# 환경 설정 (DevContainer 내부용)
# ==========================================
DB_HOST="db"
DB_NAME="game_db"
DB_USER="root"
# docker-compose.yml에 설정된 비밀번호와 일치해야 합니다.
DB_PASS="MyHardPassword123!@#" 

echo "========================================================"
echo "🛠️  Updating Database Schema on host '$DB_HOST'..."
echo "========================================================"

if ! command -v mysql &> /dev/null; then
    echo "❌ Error: 'mysql' command not found."
    echo "   Run 'sudo apt-get update && sudo apt-get install default-mysql-client -y' to install it."
    exit 1
fi

mysql -h $DB_HOST -u$DB_USER -p$DB_PASS $DB_NAME <<EOF

-- [0] users 테이블 생성 (없으면 만들기)
CREATE TABLE IF NOT EXISTS users (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(50) NOT NULL DEFAULT 'Unknown',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- [1] users 테이블 수정 (기존 테이블 마이그레이션)
-- 1-1. password 컬럼이 있다면 삭제
SET @exist := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'password' AND table_schema = '$DB_NAME');
SET @sql := IF(@exist > 0, 'ALTER TABLE users DROP COLUMN password', 'SELECT "Password column already dropped"');
PREPARE stmt FROM @sql;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-2. username 컬럼 속성 확실하게 맞추기
ALTER TABLE users MODIFY username VARCHAR(50) NOT NULL DEFAULT 'Unknown';

-- 1-3. crew_id 컬럼 추가 (없으면 추가)
-- 유저가 소속된 크루 ID를 저장. 0이면 소속 없음.
SET @exist_crew := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'crew_id' AND table_schema = '$DB_NAME');
SET @sql_crew := IF(@exist_crew = 0, 'ALTER TABLE users ADD COLUMN crew_id INT DEFAULT 0', 'SELECT "crew_id already exists"');
PREPARE stmt FROM @sql_crew;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- [2] user_auth 테이블 생성
CREATE TABLE IF NOT EXISTS user_auth (
    auth_type VARCHAR(20) NOT NULL,
    auth_key VARCHAR(255) NOT NULL,
    user_id BIGINT NOT NULL,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (auth_type, auth_key),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [3] user_progress 테이블 생성
CREATE TABLE IF NOT EXISTS user_progress (
    user_id BIGINT PRIMARY KEY,
    player_level INT DEFAULT 1,
    current_exp BIGINT DEFAULT 0,
    gold BIGINT DEFAULT 0,
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [4] user_hardware 테이블 생성 및 수정
CREATE TABLE IF NOT EXISTS user_hardware (
    user_id BIGINT PRIMARY KEY,
    cpu_level INT DEFAULT 1,
    ram_level INT DEFAULT 1,
    network_level INT DEFAULT 1,
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 기본값 강제 적용 (기존 테이블이 있어도 속성 변경)
ALTER TABLE user_hardware ALTER COLUMN cpu_level SET DEFAULT 1;
ALTER TABLE user_hardware ALTER COLUMN ram_level SET DEFAULT 1;
ALTER TABLE user_hardware ALTER COLUMN network_level SET DEFAULT 1;

-- [5] chat_logs 테이블 생성 (누락 방지)
CREATE TABLE IF NOT EXISTS chat_logs (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    session_id BIGINT NOT NULL,
    room_id INT NOT NULL DEFAULT 0,
    nickname VARCHAR(50),
    message TEXT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- [6] crews (길드) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS crews (
    id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(30) NOT NULL UNIQUE,
    leader_uid BIGINT NOT NULL,
    notice TEXT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

EOF

if [ $? -eq 0 ]; then
    echo "✅ Database schema updated successfully!"
else
    echo "❌ Failed to update schema. Check your DB password."
fi