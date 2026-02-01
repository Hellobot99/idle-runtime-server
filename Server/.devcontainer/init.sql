CREATE DATABASE IF NOT EXISTS game_db
  DEFAULT CHARACTER SET utf8mb4
  DEFAULT COLLATE utf8mb4_unicode_ci;

USE game_db;

-- 1. 유저 테이블 (기본 정보 + 성장/재화 통합)
CREATE TABLE IF NOT EXISTS users (
    id BIGINT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(50) NOT NULL DEFAULT 'Unknown',
    credits BIGINT DEFAULT 1000,
    dia BIGINT DEFAULT 0,
    level INT DEFAULT 1,
    exp BIGINT DEFAULT 0,
    crew_id INT DEFAULT 0,
    crew_role INT DEFAULT 0,           -- 크루 역할 (0=없음, 1=일반, 2=간부, 3=크루장)
    total_donated BIGINT DEFAULT 0,    -- 크루 기부 누적 크레딧
    infamy_level INT DEFAULT 0,        -- 악명 레벨 (환생 횟수)
    infamy_points BIGINT DEFAULT 0,    -- 악명 포인트 (스킬 구매용)
    last_cps_calc_time BIGINT DEFAULT 0,  -- 마지막 CPS 계산 시각 (Unix timestamp ms)
    last_logout_time BIGINT DEFAULT 0,    -- 마지막 로그아웃 시각 (Unix timestamp 초)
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