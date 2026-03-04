CREATE DATABASE IF NOT EXISTS game_db
  DEFAULT CHARACTER SET utf8mb4
  DEFAULT COLLATE utf8mb4_unicode_ci;

USE game_db;

-- 1. 유저 테이블 (기본 정보 + 성장/재화 통합)
CREATE TABLE IF NOT EXISTS users (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(50) NOT NULL DEFAULT 'Unknown' UNIQUE,
    credits BIGINT DEFAULT 1000,
    dia BIGINT DEFAULT 0,
    level INT DEFAULT 0,
    exp BIGINT DEFAULT 0,
    crew_id INT DEFAULT 0,
    crew_role INT DEFAULT 0,           -- 크루 역할 (0=없음, 1=일반, 2=간부, 3=크루장)
    total_donated BIGINT DEFAULT 0,    -- 크루 기부 누적 크레딧
    infamy_level INT DEFAULT 0,        -- 악명 레벨 (환생 횟수)
    infamy_points BIGINT DEFAULT 0,    -- 악명 포인트 (스킬 구매용)
    last_cps_calc_time BIGINT DEFAULT 0,  -- 마지막 CPS 계산 시각 (Unix timestamp ms)
    last_logout_time BIGINT DEFAULT 0,    -- 마지막 로그아웃 시각 (Unix timestamp 초)
    icon_id INT DEFAULT 0,                -- 프로필 아이콘 ID
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- 2. 유저 인증 테이블 (계정 연동 정보)
CREATE TABLE IF NOT EXISTS user_auth (
    auth_type VARCHAR(20) NOT NULL,
    auth_key VARCHAR(255) NOT NULL,
    user_id BIGINT NOT NULL,
    PRIMARY KEY (auth_type, auth_key),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 3. 하드웨어 테이블 (성장 요소 - CPU/RAM/Network)
CREATE TABLE IF NOT EXISTS user_hardware (
    user_id BIGINT PRIMARY KEY,
    cpu_level INT DEFAULT 1,
    ram_level INT DEFAULT 1,
    network_level INT DEFAULT 1,
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 4. 로그 테이블 (채팅 기록)
CREATE TABLE IF NOT EXISTS chat_logs (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    session_id BIGINT NOT NULL,
    room_id INT NOT NULL DEFAULT 0,
    nickname VARCHAR(50),
    message TEXT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- 5. 크루(길드) 테이블
CREATE TABLE IF NOT EXISTS crews (
    id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(30) NOT NULL UNIQUE,  -- 크루 이름 중복 불가
    leader_uid BIGINT NOT NULL,        -- 길드장 UID
    notice TEXT,                       -- 공지사항
    crew_level INT DEFAULT 1,          -- 크루 레벨
    crew_exp BIGINT DEFAULT 0,         -- 크루 경험치
    total_donations BIGINT DEFAULT 0,  -- 총 기부 크레딧
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- 6. 유저 보유 툴 테이블
CREATE TABLE IF NOT EXISTS user_tools (
    user_id BIGINT NOT NULL,
    tool_id INT NOT NULL,
    acquired_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id, tool_id),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 7. 유저 장착 툴 테이블 (슬롯 순서 보존)
CREATE TABLE IF NOT EXISTS user_equipped_tools (
    user_id BIGINT NOT NULL,
    slot_index INT NOT NULL,
    tool_id INT NOT NULL,
    PRIMARY KEY (user_id, slot_index),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 8. 유저 업적 완료 테이블
CREATE TABLE IF NOT EXISTS user_achievements (
    user_id BIGINT NOT NULL,
    achievement_id INT NOT NULL,
    completed_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id, achievement_id),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 9. 유저 범용 카운터 테이블
CREATE TABLE IF NOT EXISTS user_counters (
    user_id BIGINT NOT NULL,
    counter_key VARCHAR(50) NOT NULL,
    counter_value BIGINT DEFAULT 0,
    PRIMARY KEY (user_id, counter_key),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 10. 메가코프 진행 상황 테이블
CREATE TABLE IF NOT EXISTS user_megacorp (
    user_id BIGINT PRIMARY KEY,
    current_stage_id INT DEFAULT 7001,
    max_cleared_id INT DEFAULT 0,
    entry_time TIMESTAMP NULL,
    total_credit_per_sec DOUBLE DEFAULT 0.0,
    last_reward_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 11. 유저 악명 스킬 테이블
CREATE TABLE IF NOT EXISTS user_skills (
    user_id BIGINT NOT NULL,
    skill_id INT NOT NULL,
    acquired_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id, skill_id),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- 12. 일일 던전 진행 테이블
CREATE TABLE IF NOT EXISTS user_daily_dungeon (
    user_id BIGINT NOT NULL,
    dungeon_type INT NOT NULL,  -- 0=크레딧, 1=툴
    clear_count INT DEFAULT 0,
    last_clear_date DATE,
    PRIMARY KEY (user_id, dungeon_type),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- ============================================================
-- 밸런스 모니터링 로그 테이블 (Balance Patch v2.0)
-- ============================================================

-- 13. CPS 계산 로그
CREATE TABLE IF NOT EXISTS balance_cps_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    base_cps DOUBLE NOT NULL COMMENT '기본 CPS (하드웨어)',
    tool_cpu_eff DOUBLE NOT NULL COMMENT 'CPU 툴 효율 합계',
    tool_ram_eff DOUBLE NOT NULL COMMENT 'RAM 툴 효율 합계',
    tool_net_eff DOUBLE NOT NULL COMMENT 'NET 툴 효율 합계',
    skill_multiplier DOUBLE NOT NULL COMMENT '스킬 배율',
    final_cps DOUBLE NOT NULL COMMENT '최종 CPS',
    equipped_tools JSON COMMENT '장착된 툴 ID 리스트',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_level (player_level),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
) COMMENT='CPS 계산 로그 - 밸런스 분석용';

-- 14. 밸런스 경고 로그
CREATE TABLE IF NOT EXISTS balance_warning_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    warning_type VARCHAR(50) NOT NULL COMMENT '경고 타입: CPU_EFF_CAP, RAM_EFF_CAP, NET_EFF_CAP, LOG_SCALING',
    original_value DOUBLE NOT NULL COMMENT '원래 값',
    capped_value DOUBLE NOT NULL COMMENT '캡 적용 후 값',
    details TEXT COMMENT '추가 상세 정보',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_type (user_id, warning_type),
    INDEX idx_type_time (warning_type, created_at),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
) COMMENT='밸런스 경고 로그 - 캡/스케일링 적용 기록';

-- 15. 레벨업 로그
CREATE TABLE IF NOT EXISTS player_levelup_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    old_level INT NOT NULL,
    new_level INT NOT NULL,
    total_exp BIGINT NOT NULL COMMENT '누적 경험치',
    credits_earned BIGINT NOT NULL COMMENT '레벨업 중 획득한 크레딧 (추정)',
    time_spent_seconds INT COMMENT '이전 레벨에서 소요 시간 (초)',
    current_cps DOUBLE COMMENT '레벨업 시점의 CPS',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_level (new_level),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
) COMMENT='레벨업 로그 - 진행 속도 분석용';

-- 16. 툴 거래 로그
CREATE TABLE IF NOT EXISTS tool_transaction_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    tool_id INT NOT NULL COMMENT '툴 ID',
    tool_grade VARCHAR(20) NOT NULL COMMENT '툴 등급: 일반, 희귀, 영웅, 전설',
    transaction_type VARCHAR(20) NOT NULL COMMENT '거래 타입: BUY, DROP',
    price BIGINT COMMENT '구매 가격 (구매 시)',
    drop_source VARCHAR(50) COMMENT '드랍 출처: DAILY_DUNGEON, EVENT 등',
    user_credits_after BIGINT COMMENT '거래 후 보유 크레딧',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_tool_type (tool_id, transaction_type),
    INDEX idx_grade_type (tool_grade, transaction_type),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
) COMMENT='툴 거래 로그 - 경제 분석용';

-- 17. 메가코프 클리어 로그
CREATE TABLE IF NOT EXISTS megacorp_clear_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    stage_id INT NOT NULL COMMENT '클리어한 스테이지 ID',
    stage_tier INT NOT NULL COMMENT '스테이지 티어',
    clear_time_seconds INT NOT NULL COMMENT '클리어 소요 시간 (초)',
    player_dps DOUBLE NOT NULL COMMENT '플레이어 DPS',
    boss_hp BIGINT NOT NULL COMMENT '보스 체력',
    reward_credits BIGINT NOT NULL COMMENT '클리어 보상 크레딧',
    reward_cps DOUBLE NOT NULL COMMENT '점령 보상 CPS',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_stage (user_id, stage_id),
    INDEX idx_tier_time (stage_tier, created_at),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
) COMMENT='메가코프 클리어 로그 - 난이도 분석용';

-- 18. 크레딧 추이 로그
CREATE TABLE IF NOT EXISTS credit_tracking_log (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    user_id BIGINT NOT NULL,
    player_level INT NOT NULL,
    total_credits BIGINT NOT NULL COMMENT '현재 보유 크레딧',
    credits_earned_1h BIGINT COMMENT '최근 1시간 획득량 (추정)',
    current_cps DOUBLE NOT NULL COMMENT '현재 CPS',
    playtime_hours DOUBLE COMMENT '총 플레이 시간 (시간)',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_user_time (user_id, created_at),
    INDEX idx_time (created_at),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
) COMMENT='크레딧 추이 로그 - 경제 추이 분석용';