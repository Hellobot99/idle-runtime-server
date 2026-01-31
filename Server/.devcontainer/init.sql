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