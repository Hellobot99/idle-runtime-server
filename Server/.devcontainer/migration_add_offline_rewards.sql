-- Migration script to add offline reward and missing features support
-- Run this on existing databases to add new columns and tables

USE game_db;

-- Add missing columns to users table
ALTER TABLE users
    ADD COLUMN IF NOT EXISTS infamy_level INT DEFAULT 0 COMMENT '악명 레벨 (환생 횟수)',
    ADD COLUMN IF NOT EXISTS infamy_points BIGINT DEFAULT 0 COMMENT '악명 포인트 (스킬 구매용)',
    ADD COLUMN IF NOT EXISTS last_cps_calc_time BIGINT DEFAULT 0 COMMENT '마지막 CPS 계산 시각 (Unix timestamp ms)',
    ADD COLUMN IF NOT EXISTS last_logout_time BIGINT DEFAULT 0 COMMENT '마지막 로그아웃 시각 (Unix timestamp 초)';

-- Create user_megacorp table if not exists
CREATE TABLE IF NOT EXISTS user_megacorp (
    user_id BIGINT PRIMARY KEY,
    current_stage_id INT DEFAULT 7001,
    max_cleared_id INT DEFAULT 0,
    entry_time TIMESTAMP NULL,
    total_credit_per_sec DOUBLE DEFAULT 0.0,
    last_reward_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- Create user_skills table if not exists
CREATE TABLE IF NOT EXISTS user_skills (
    user_id BIGINT NOT NULL,
    skill_id INT NOT NULL,
    acquired_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id, skill_id),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- Create user_daily_dungeon table if not exists
CREATE TABLE IF NOT EXISTS user_daily_dungeon (
    user_id BIGINT NOT NULL,
    dungeon_type INT NOT NULL,
    clear_count INT DEFAULT 0,
    last_clear_date DATE,
    PRIMARY KEY (user_id, dungeon_type),
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
);

-- Verify changes
SELECT COLUMN_NAME, DATA_TYPE, COLUMN_DEFAULT, COLUMN_COMMENT
FROM INFORMATION_SCHEMA.COLUMNS
WHERE TABLE_SCHEMA = 'game_db'
  AND TABLE_NAME = 'users'
  AND COLUMN_NAME IN ('infamy_level', 'infamy_points', 'last_cps_calc_time', 'last_logout_time');
