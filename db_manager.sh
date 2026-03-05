#!/bin/bash

# ==========================================
# [설정] DB 접속 정보
# ==========================================
DB_HOST="db"
DB_USER="root"
DB_PASS="MyHardPassword123!@#"
DB_NAME="game_db"

# ==========================================
# [유틸] 색상 및 함수 정의
# ==========================================
RED='\033[0;31m'
GREEN='\033[0;32m'
BLUE='\033[0;34m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m'

function run_sql() {
    docker exec server_db_1 mysql -u "$DB_USER" -p"$DB_PASS" "$DB_NAME" -e "$1"
}

function run_sql_silent() {
    docker exec server_db_1 mysql -u "$DB_USER" -p"$DB_PASS" "$DB_NAME" -N -e "$1" 2>/dev/null
}

function print_header() {
    clear
    echo -e "${BLUE}#################################################${NC}"
    echo -e "${BLUE}#           GAME SERVER DB MANAGER              #${NC}"
    echo -e "${BLUE}#################################################${NC}"
}

# ==========================================
# [기능 1] 유저 목록 조회
# ==========================================
function list_users() {
    echo -e "\n${YELLOW}>> 유저 목록${NC}"
    run_sql "SELECT id, username, level, exp, credits, dia, infamy_level, infamy_points, crew_id FROM users ORDER BY id ASC;"
}

# ==========================================
# [기능 2] 유저 상세 조회
# ==========================================
function view_user() {
    list_users
    echo ""
    read -p "조회할 유저 닉네임: " target_name
    if [ -z "$target_name" ]; then return; fi

    echo -e "\n${CYAN}-- 기본 정보 --${NC}"
    run_sql "SELECT id, username, level, exp, credits, dia, infamy_level, infamy_points, icon_id, crew_id, crew_role, total_donated FROM users WHERE username='$target_name';"

    echo -e "\n${CYAN}-- 하드웨어 --${NC}"
    run_sql "SELECT cpu_level, ram_level, network_level FROM user_hardware WHERE user_id=(SELECT id FROM users WHERE username='$target_name');"

    echo -e "\n${CYAN}-- 메가코프 --${NC}"
    run_sql "SELECT current_stage_id, max_cleared_id, total_credit_per_sec FROM user_megacorp WHERE user_id=(SELECT id FROM users WHERE username='$target_name');"

    echo -e "\n${CYAN}-- 보유 툴 --${NC}"
    run_sql "SELECT tool_id FROM user_tools WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY tool_id;"

    echo -e "\n${CYAN}-- 장착 툴 --${NC}"
    run_sql "SELECT slot_index, tool_id FROM user_equipped_tools WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY slot_index;"

    echo -e "\n${CYAN}-- 악명 스킬 --${NC}"
    run_sql "SELECT skill_id FROM user_skills WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY skill_id;"

    echo -e "\n${CYAN}-- 완료 업적 수 --${NC}"
    run_sql "SELECT COUNT(*) as achievement_count FROM user_achievements WHERE user_id=(SELECT id FROM users WHERE username='$target_name');"
}

# ==========================================
# [기능 3] 특정 유저 삭제
# ==========================================
function delete_user() {
    list_users
    echo ""
    read -p "삭제할 유저 닉네임: " target_name
    if [ -z "$target_name" ]; then return; fi

    read -p "${RED}정말 삭제하시겠습니까? (yes): ${NC}" confirm
    if [[ "$confirm" != "yes" ]]; then echo "취소."; return; fi

    SQL="SET FOREIGN_KEY_CHECKS=0; DELETE FROM users WHERE username='$target_name'; SET FOREIGN_KEY_CHECKS=1;"
    run_sql "$SQL"
    echo -e "${GREEN}>> '$target_name' 삭제 완료.${NC}"
}

# ==========================================
# [기능 4] 유저 생성 (간편)
# ==========================================
function create_user() {
    read -p "생성할 유저 닉네임: " new_name
    if [ -z "$new_name" ]; then return; fi

    SQL="INSERT INTO users (username, level, exp, credits, dia) VALUES ('$new_name', 0, 0, 1000, 0);"
    run_sql "$SQL"
    echo -e "${GREEN}>> 유저 '$new_name' 생성 완료 (레벨 0, 크레딧 1000)${NC}"
}

# ==========================================
# [기능 5] 재화/레벨 수정 (치트)
# ==========================================
function modify_user() {
    list_users
    echo ""
    read -p "수정할 유저 닉네임: " target_name
    if [ -z "$target_name" ]; then return; fi

    echo ""
    echo "1. 크레딧 변경"
    echo "2. 다이아 변경"
    echo "3. 레벨 변경"
    echo "4. EXP 변경"
    echo "5. 악명 레벨 변경"
    echo "6. 악명 포인트 변경"
    echo "7. 하드웨어 레벨 변경 (CPU/RAM/NET)"
    echo "8. 튜토리얼 초기화 (레벨 0, EXP 0)"
    read -p "선택: " mod_choice

    case $mod_choice in
        1)
            read -p "크레딧 값: " val
            SQL="UPDATE users SET credits=$val WHERE username='$target_name';"
            ;;
        2)
            read -p "다이아 값: " val
            SQL="UPDATE users SET dia=$val WHERE username='$target_name';"
            ;;
        3)
            read -p "레벨 값: " val
            SQL="UPDATE users SET level=$val WHERE username='$target_name';"
            ;;
        4)
            read -p "EXP 값: " val
            SQL="UPDATE users SET exp=$val WHERE username='$target_name';"
            ;;
        5)
            read -p "악명 레벨: " val
            SQL="UPDATE users SET infamy_level=$val WHERE username='$target_name';"
            ;;
        6)
            read -p "악명 포인트: " val
            SQL="UPDATE users SET infamy_points=$val WHERE username='$target_name';"
            ;;
        7)
            read -p "CPU 레벨: " cpu
            read -p "RAM 레벨: " ram
            read -p "NET 레벨: " net
            SQL="UPDATE user_hardware SET cpu_level=$cpu, ram_level=$ram, network_level=$net WHERE user_id=(SELECT id FROM users WHERE username='$target_name');"
            ;;
        8)
            SQL="UPDATE users SET level=0, exp=0 WHERE username='$target_name';"
            ;;
        *)
            echo "취소."; return ;;
    esac

    run_sql "$SQL"
    echo -e "${GREEN}>> 수정 완료!${NC}"
}

# ==========================================
# [기능 6] 밸런스 로그 조회
# ==========================================
function view_balance_logs() {
    echo ""
    echo "1. 최근 레벨업 로그"
    echo "2. 밸런스 경고 로그"
    echo "3. 유저별 레벨업 내역"
    echo "4. 툴 거래 로그"
    echo "5. 메가코프 클리어 로그"
    echo "6. 크레딧 추이 로그"
    echo "7. CPS 계산 로그"
    echo "8. 유저별 전체 로그"
    read -p "선택: " log_choice
    read -p "조회 건수 (기본 20): " log_limit
    log_limit=${log_limit:-20}

    case $log_choice in
        1)
            run_sql "SELECT user_id, old_level, new_level, total_exp, current_cps, created_at FROM player_levelup_log ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        2)
            run_sql "SELECT user_id, player_level, warning_type, original_value, capped_value, created_at FROM balance_warning_log ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        3)
            list_users
            echo ""
            read -p "유저 닉네임: " target_name
            run_sql "SELECT old_level, new_level, total_exp, current_cps, created_at FROM player_levelup_log WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        4)
            run_sql "SELECT user_id, player_level, tool_id, tool_grade, transaction_type, price, drop_source, user_credits_after, created_at FROM tool_transaction_log ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        5)
            run_sql "SELECT user_id, player_level, stage_id, stage_tier, clear_time_seconds, player_dps, reward_credits, reward_cps, created_at FROM megacorp_clear_log ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        6)
            run_sql "SELECT user_id, player_level, total_credits, credits_earned_1h, current_cps, playtime_hours, created_at FROM credit_tracking_log ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        7)
            run_sql "SELECT user_id, player_level, base_cps, final_cps, skill_multiplier, equipped_tools, created_at FROM balance_cps_log ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        8)
            list_users
            echo ""
            read -p "유저 닉네임: " target_name
            echo -e "\n${CYAN}-- 레벨업 --${NC}"
            run_sql "SELECT old_level, new_level, current_cps, created_at FROM player_levelup_log WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY created_at DESC LIMIT $log_limit;"
            echo -e "\n${CYAN}-- 툴 거래 --${NC}"
            run_sql "SELECT tool_id, tool_grade, transaction_type, price, created_at FROM tool_transaction_log WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY created_at DESC LIMIT $log_limit;"
            echo -e "\n${CYAN}-- 메가코프 클리어 --${NC}"
            run_sql "SELECT stage_id, stage_tier, clear_time_seconds, reward_credits, created_at FROM megacorp_clear_log WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY created_at DESC LIMIT $log_limit;"
            echo -e "\n${CYAN}-- 크레딧 추이 --${NC}"
            run_sql "SELECT total_credits, current_cps, playtime_hours, created_at FROM credit_tracking_log WHERE user_id=(SELECT id FROM users WHERE username='$target_name') ORDER BY created_at DESC LIMIT $log_limit;"
            ;;
        *)
            echo "취소." ;;
    esac
}

# ==========================================
# [기능 9] 전체 초기화 (WIPE)
# ==========================================
function truncate_all() {
    echo -e "\n${RED}!!! 경고 !!! DB 및 Redis 모든 데이터가 삭제됩니다.${NC}"
    read -p "정말 초기화 하시겠습니까? (type 'yes'): " confirm
    if [[ "$confirm" != "yes" ]]; then echo "취소."; return; fi

    TABLES=$(run_sql_silent "SHOW TABLES")
    SQL="SET FOREIGN_KEY_CHECKS = 0;"
    for T in $TABLES; do
        SQL="${SQL} TRUNCATE TABLE \`$T\`;"
    done
    SQL="${SQL} SET FOREIGN_KEY_CHECKS = 1;"

    run_sql "$SQL"
    echo -e "${GREEN}✨ DB 초기화 완료.${NC}"

    docker exec server_redis_1 redis-cli FLUSHALL
    echo -e "${GREEN}✨ Redis 초기화 완료.${NC}"
}

# ==========================================
# [메인 루프]
# ==========================================
while true; do
    print_header
    echo "1. 유저 목록 조회"
    echo "2. 유저 상세 조회 (하드웨어/메가코프/툴/스킬)"
    echo "3. 유저 생성"
    echo "4. 유저 정보 수정 (크레딧/레벨/EXP/악명/하드웨어)"
    echo "5. 유저 삭제"
    echo "6. 밸런스 로그 조회"
    echo "-----------------------------------"
    echo -e "${RED}9. 전체 데이터 초기화 (TRUNCATE ALL)${NC}"
    echo "0. 종료"
    echo "-----------------------------------"
    read -p "명령 선택: " choice

    case $choice in
        1) list_users ;;
        2) view_user ;;
        3) create_user ;;
        4) modify_user ;;
        5) delete_user ;;
        6) view_balance_logs ;;
        9) truncate_all ;;
        0) echo "Bye!"; exit 0 ;;
        *) echo "잘못된 선택." ;;
    esac

    echo ""
    read -p "엔터를 누르면 메뉴로 돌아갑니다..." dummy
done
