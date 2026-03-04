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
    credits BIGINT DEFAULT 1000,  -- [수정] gold -> credits
    dia BIGINT DEFAULT 0,
    level INT DEFAULT 0,
    exp BIGINT DEFAULT 0,
    crew_id INT DEFAULT 0,
    icon_id INT DEFAULT 0,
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

-- 1-2a. username UNIQUE 제약 추가 (닉네임 중복 방지) [NEW]
SET @exist_uk_username := (SELECT COUNT(*) FROM information_schema.table_constraints WHERE constraint_name = 'uk_username' AND table_name = 'users' AND table_schema = '$DB_NAME');
SET @sql_uk_username := IF(@exist_uk_username = 0, 'ALTER TABLE users ADD UNIQUE KEY uk_username (username)', 'SELECT "uk_username already exists"');
PREPARE stmt FROM @sql_uk_username;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-3. crew_id 컬럼 추가 (없으면 추가)
SET @exist_crew := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'crew_id' AND table_schema = '$DB_NAME');
SET @sql_crew := IF(@exist_crew = 0, 'ALTER TABLE users ADD COLUMN crew_id INT DEFAULT 0', 'SELECT "crew_id already exists"');
PREPARE stmt FROM @sql_crew;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-4. credits 컬럼 추가 [NEW] (기존 gold 대체)
SET @exist_credits := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'credits' AND table_schema = '$DB_NAME');
SET @sql_credits := IF(@exist_credits = 0, 'ALTER TABLE users ADD COLUMN credits BIGINT DEFAULT 1000', 'SELECT "credits already exists"');
PREPARE stmt FROM @sql_credits;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-4b. 기존 gold 컬럼이 있다면 credits로 이름 변경 (데이터 보존)
SET @exist_old_gold := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'gold' AND table_schema = '$DB_NAME');
SET @sql_old_gold := IF(@exist_old_gold > 0, 'ALTER TABLE users CHANGE COLUMN gold credits BIGINT DEFAULT 1000', 'SELECT "No gold column to rename"');
PREPARE stmt FROM @sql_old_gold;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-5. dia 컬럼 추가 [NEW]
SET @exist_dia := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'dia' AND table_schema = '$DB_NAME');
SET @sql_dia := IF(@exist_dia = 0, 'ALTER TABLE users ADD COLUMN dia BIGINT DEFAULT 0', 'SELECT "dia already exists"');
PREPARE stmt FROM @sql_dia;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-6. level 컬럼 추가 [NEW]
SET @exist_level := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'level' AND table_schema = '$DB_NAME');
SET @sql_level := IF(@exist_level = 0, 'ALTER TABLE users ADD COLUMN level INT DEFAULT 0', 'SELECT "level already exists"');
PREPARE stmt FROM @sql_level;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-7. exp 컬럼 추가 [NEW]
SET @exist_exp := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'exp' AND table_schema = '$DB_NAME');
SET @sql_exp := IF(@exist_exp = 0, 'ALTER TABLE users ADD COLUMN exp BIGINT DEFAULT 0', 'SELECT "exp already exists"');
PREPARE stmt FROM @sql_exp;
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

-- [3] user_progress 테이블 (삭제됨 - users 테이블로 통합)
-- 레거시 테이블이므로 [7]에서 DROP 처리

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
    crew_level INT DEFAULT 1,
    crew_exp BIGINT DEFAULT 0,
    total_donations BIGINT DEFAULT 0,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- 6-1. crews 테이블에 crew_level 컬럼 추가 (기존 테이블 마이그레이션)
SET @exist_crew_level := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'crews' AND column_name = 'crew_level' AND table_schema = '$DB_NAME');
SET @sql_crew_level := IF(@exist_crew_level = 0, 'ALTER TABLE crews ADD COLUMN crew_level INT DEFAULT 1', 'SELECT "crew_level already exists"');
PREPARE stmt FROM @sql_crew_level;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 6-2. crews 테이블에 crew_exp 컬럼 추가
SET @exist_crew_exp := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'crews' AND column_name = 'crew_exp' AND table_schema = '$DB_NAME');
SET @sql_crew_exp := IF(@exist_crew_exp = 0, 'ALTER TABLE crews ADD COLUMN crew_exp BIGINT DEFAULT 0', 'SELECT "crew_exp already exists"');
PREPARE stmt FROM @sql_crew_exp;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 6-3. crews 테이블에 total_donations 컬럼 추가
SET @exist_crew_donations := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'crews' AND column_name = 'total_donations' AND table_schema = '$DB_NAME');
SET @sql_crew_donations := IF(@exist_crew_donations = 0, 'ALTER TABLE crews ADD COLUMN total_donations BIGINT DEFAULT 0', 'SELECT "total_donations already exists"');
PREPARE stmt FROM @sql_crew_donations;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-8. total_donated 컬럼 추가 (크루 기부 누적) [NEW]
SET @exist_total_donated := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'total_donated' AND table_schema = '$DB_NAME');
SET @sql_total_donated := IF(@exist_total_donated = 0, 'ALTER TABLE users ADD COLUMN total_donated BIGINT DEFAULT 0', 'SELECT "total_donated already exists"');
PREPARE stmt FROM @sql_total_donated;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-9. crew_role 컬럼 추가 (크루 역할: 0=없음, 1=일반, 2=간부, 3=크루장) [NEW]
SET @exist_crew_role := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'crew_role' AND table_schema = '$DB_NAME');
SET @sql_crew_role := IF(@exist_crew_role = 0, 'ALTER TABLE users ADD COLUMN crew_role INT DEFAULT 0', 'SELECT "crew_role already exists"');
PREPARE stmt FROM @sql_crew_role;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-10. last_cps_calc_time 컬럼 추가 (CPS 온디맨드 계산용) [NEW]
SET @exist_last_cps := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'last_cps_calc_time' AND table_schema = '$DB_NAME');
SET @sql_last_cps := IF(@exist_last_cps = 0, 'ALTER TABLE users ADD COLUMN last_cps_calc_time BIGINT DEFAULT 0', 'SELECT "last_cps_calc_time already exists"');
PREPARE stmt FROM @sql_last_cps;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-11. last_logout_time 컬럼 추가 (오프라인 보상 계산용) [NEW]
SET @exist_last_logout := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'last_logout_time' AND table_schema = '$DB_NAME');
SET @sql_last_logout := IF(@exist_last_logout = 0, 'ALTER TABLE users ADD COLUMN last_logout_time BIGINT DEFAULT 0', 'SELECT "last_logout_time already exists"');
PREPARE stmt FROM @sql_last_logout;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 1-12. level 컬럼 DEFAULT 0으로 변경 (튜토리얼 미완료 = 레벨 0) [MIGRATION]
ALTER TABLE users MODIFY COLUMN level INT DEFAULT 0;

-- 1-13. icon_id 컬럼 추가 (프로필 아이콘) [NEW]
SET @exist_icon_id := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'icon_id' AND table_schema = '$DB_NAME');
SET @sql_icon_id := IF(@exist_icon_id = 0, 'ALTER TABLE users ADD COLUMN icon_id INT DEFAULT 0', 'SELECT "icon_id already exists"');
PREPARE stmt FROM @sql_icon_id;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- [7] user_progress 테이블 삭제 (레거시 - users 테이블로 대체됨)
DROP TABLE IF EXISTS user_progress;

-- [8] user_megacorp (메가코프 진행) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS user_megacorp (
    user_id BIGINT PRIMARY KEY,
    current_stage_id INT DEFAULT 7001,         -- 현재 도전 가능한 스테이지 (첫 스테이지부터 시작)
    max_cleared_id INT DEFAULT 0,              -- 최고 클리어 스테이지 (0 = 아직 클리어 없음)
    entry_time TIMESTAMP NULL,                 -- 입장 시간 (클리어 시간 검증용)
    total_credit_per_sec DOUBLE DEFAULT 0.0,   -- 점령 보상 합계 (초당 크레딧)
    last_reward_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,  -- 마지막 점령 보상 수령 시간
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [9] user_tools (유저 보유 툴) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS user_tools (
    user_id BIGINT NOT NULL,
    tool_id INT NOT NULL,
    acquired_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id, tool_id),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [10] user_equipped_tools (유저 장착 툴) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS user_equipped_tools (
    user_id BIGINT NOT NULL,
    slot_index INT NOT NULL,
    tool_id INT NOT NULL,
    PRIMARY KEY (user_id, slot_index),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [11] 악명 시스템: users 테이블에 infamy 컬럼 추가 [NEW]
SET @exist_infamy_level := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'infamy_level' AND table_schema = '$DB_NAME');
SET @sql_infamy_level := IF(@exist_infamy_level = 0, 'ALTER TABLE users ADD COLUMN infamy_level INT DEFAULT 0', 'SELECT "infamy_level already exists"');
PREPARE stmt FROM @sql_infamy_level;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @exist_infamy_points := (SELECT COUNT(*) FROM information_schema.columns WHERE table_name = 'users' AND column_name = 'infamy_points' AND table_schema = '$DB_NAME');
SET @sql_infamy_points := IF(@exist_infamy_points = 0, 'ALTER TABLE users ADD COLUMN infamy_points BIGINT DEFAULT 0', 'SELECT "infamy_points already exists"');
PREPARE stmt FROM @sql_infamy_points;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- [12] user_skills (악명 스킬) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS user_skills (
    user_id BIGINT NOT NULL,
    skill_id INT NOT NULL,
    acquired_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id, skill_id),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [13] user_daily_dungeon (일일 던전 진행) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS user_daily_dungeon (
    user_id BIGINT NOT NULL,
    dungeon_type TINYINT NOT NULL,   -- 0=크레딧, 1=툴
    clear_count INT DEFAULT 0,
    last_clear_date DATE,
    PRIMARY KEY (user_id, dungeon_type),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [14] user_achievements (업적 완료) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS user_achievements (
    user_id BIGINT NOT NULL,
    achievement_id INT NOT NULL,
    completed_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id, achievement_id),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [15] user_counters (범용 카운터) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS user_counters (
    user_id BIGINT NOT NULL,
    counter_key VARCHAR(50) NOT NULL,
    counter_value BIGINT DEFAULT 0,
    PRIMARY KEY (user_id, counter_key),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- ============================================================
-- [16] 밸런스 모니터링 로그 테이블 (Balance Patch v2.0)
-- ============================================================

-- 16-1. CPS 계산 로그
CREATE TABLE IF NOT EXISTS balance_cps_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    base_cps DOUBLE NOT NULL,
    tool_cpu_eff DOUBLE NOT NULL,
    tool_ram_eff DOUBLE NOT NULL,
    tool_net_eff DOUBLE NOT NULL,
    skill_multiplier DOUBLE NOT NULL,
    final_cps DOUBLE NOT NULL,
    equipped_tools JSON,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_level (player_level),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 16-2. 밸런스 경고 로그
CREATE TABLE IF NOT EXISTS balance_warning_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    warning_type VARCHAR(50) NOT NULL,
    original_value DOUBLE NOT NULL,
    capped_value DOUBLE NOT NULL,
    details TEXT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_type (user_id, warning_type),
    INDEX idx_type_time (warning_type, created_at),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 16-3. 레벨업 로그
CREATE TABLE IF NOT EXISTS player_levelup_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    old_level INT NOT NULL,
    new_level INT NOT NULL,
    total_exp BIGINT NOT NULL,
    credits_earned BIGINT NOT NULL,
    time_spent_seconds INT,
    current_cps DOUBLE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_level (new_level),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 16-4. 툴 거래 로그
CREATE TABLE IF NOT EXISTS tool_transaction_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    tool_id INT NOT NULL,
    tool_grade VARCHAR(20) NOT NULL,
    transaction_type VARCHAR(20) NOT NULL,
    price BIGINT,
    drop_source VARCHAR(50),
    user_credits_after BIGINT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_tool_type (tool_id, transaction_type),
    INDEX idx_grade_type (tool_grade, transaction_type),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 16-5. 메가코프 클리어 로그
CREATE TABLE IF NOT EXISTS megacorp_clear_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    stage_id INT NOT NULL,
    stage_tier INT NOT NULL,
    clear_time_seconds INT NOT NULL,
    player_dps DOUBLE NOT NULL,
    boss_hp BIGINT NOT NULL,
    reward_credits BIGINT NOT NULL,
    reward_cps DOUBLE NOT NULL,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_stage (user_id, stage_id),
    INDEX idx_tier_time (stage_tier, created_at),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- [17] crew_pending_requests (크루 가입 신청) 테이블 생성 [NEW]
CREATE TABLE IF NOT EXISTS crew_pending_requests (
    crew_id INT NOT NULL,
    player_uid BIGINT NOT NULL,
    requested_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (crew_id, player_uid),
    FOREIGN KEY (crew_id) REFERENCES crews(id) ON DELETE CASCADE,
    FOREIGN KEY (player_uid) REFERENCES users(id) ON DELETE CASCADE
);

-- 16-6. 크레딧 추이 로그
CREATE TABLE IF NOT EXISTS credit_tracking_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    total_credits BIGINT NOT NULL,
    credits_earned_1h BIGINT,
    current_cps DOUBLE NOT NULL,
    playtime_hours DOUBLE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_time (created_at),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

EOF

if [ $? -eq 0 ]; then
    echo "✅ Database schema updated successfully!"
else
    echo "❌ Failed to update schema. Check your DB password."
fi