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
NC='\033[0m' # No Color

function run_sql() {
    mysql -h "$DB_HOST" -u "$DB_USER" -p"$DB_PASS" "$DB_NAME" -e "$1"
}

function run_sql_silent() {
    mysql -h "$DB_HOST" -u "$DB_USER" -p"$DB_PASS" "$DB_NAME" -N -e "$1" 2>/dev/null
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
    echo -e "\n${YELLOW}>> 현재 유저 목록 조회${NC}"
    run_sql "SELECT id, username, level, credits, dia, infamy_level FROM users ORDER BY id ASC;"
}

# ==========================================
# [기능 2] 특정 유저 삭제
# ==========================================
function delete_user() {
    list_users
    echo ""
    read -p "삭제할 유저의 닉네임(username)을 입력하세요: " target_name
    
    if [ -z "$target_name" ]; then return; fi

    # 외래 키 제약 조건 때문에 관련 테이블 데이터가 있으면 삭제 안 될 수 있음.
    # 강제 삭제를 위해 FK 체크 해제 후 진행
    SQL="SET FOREIGN_KEY_CHECKS=0; DELETE FROM users WHERE username='$target_name'; SET FOREIGN_KEY_CHECKS=1;"
    run_sql "$SQL"
    
    echo -e "${GREEN}>> '$target_name' 유저 삭제 명령 실행 완료.${NC}"
}

# ==========================================
# [기능 3] 유저 생성 (간편)
# ==========================================
function create_user() {
    read -p "생성할 유저 닉네임 입력: " new_name
    if [ -z "$new_name" ]; then return; fi

    SQL="INSERT INTO users (username, level, credits, dia) VALUES ('$new_name', 1, 1000, 0);"
    run_sql "$SQL"
    echo -e "${GREEN}>> 유저 '$new_name' 생성 완료!${NC}"
}

# ==========================================
# [기능 4] 재화/레벨 수정 (치트)
# ==========================================
function modify_user() {
    list_users
    echo ""
    read -p "수정할 유저 닉네임: " target_name
    if [ -z "$target_name" ]; then return; fi

    echo "1. 크레딧(Gold) 변경"
    echo "2. 다이아(Dia) 변경"
    echo "3. 레벨(Level) 변경"
    echo "4. 악명(Infamy) 변경"
    read -p "선택: " mod_choice

    case $mod_choice in
        1)
            read -p "변경할 금액 (예: 100000): " val
            SQL="UPDATE users SET credits = $val WHERE username='$target_name';"
            ;;
        2)
            read -p "변경할 다이아 개수: " val
            SQL="UPDATE users SET dia = $val WHERE username='$target_name';"
            ;;
        3)
            read -p "변경할 레벨: " val
            SQL="UPDATE users SET level = $val WHERE username='$target_name';"
            ;;
        4)
            read -p "변경할 악명 레벨: " val
            SQL="UPDATE users SET infamy_level = $val WHERE username='$target_name';"
            ;;
        *)
            echo "취소됨."
            return
            ;;
    esac

    run_sql "$SQL"
    echo -e "${GREEN}>> 수정 완료!${NC}"
}

# ==========================================
# [기능 9] 전체 초기화 (WIPE)
# ==========================================
function truncate_all() {
    echo -e "\n${RED}!!! 경고 !!! 데이터베이스의 [모든 데이터]가 삭제됩니다.${NC}"
    echo -e "${RED}!!! 경고 !!! 유저 ID도 1번부터 초기화됩니다.${NC}"
    read -p "정말 초기화 하시겠습니까? (type 'yes'): " confirm

    if [[ "$confirm" != "yes" ]]; then
        echo "취소되었습니다."
        return
    fi

    TABLES=$(run_sql_silent "SHOW TABLES")
    SQL="SET FOREIGN_KEY_CHECKS = 0;"
    for T in $TABLES; do
        SQL="${SQL} TRUNCATE TABLE \`$T\`;"
    done
    SQL="${SQL} SET FOREIGN_KEY_CHECKS = 1;"
    
    run_sql "$SQL"
    echo -e "${GREEN}✨ 모든 데이터가 깨끗하게 삭제되었습니다.${NC}"
}

# ==========================================
# [메인 루프]
# ==========================================
while true; do
    print_header
    echo "1. 유저 목록 조회 (List)"
    echo "2. 유저 생성 (Create)"
    echo "3. 유저 정보 수정 (Modify - 돈/레벨 등)"
    echo "4. 특정 유저 삭제 (Delete)"
    echo "-----------------------------------"
    echo -e "${RED}9. 전체 데이터 초기화 (TRUNCATE ALL)${NC}"
    echo "0. 종료 (Exit)"
    echo "-----------------------------------"
    read -p "명령을 선택하세요: " choice

    case $choice in
        1) list_users ;;
        2) create_user ;;
        3) modify_user ;;
        4) delete_user ;;
        9) truncate_all ;;
        0) echo "Bye!"; exit 0 ;;
        *) echo "잘못된 선택입니다." ;;
    esac

    echo ""
    read -p "엔터를 누르면 메뉴로 돌아갑니다..." dummy
done