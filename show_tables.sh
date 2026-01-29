#!/bin/bash

# DB 접속 정보 (환경에 맞게 수정하세요)
DB_HOST="db"
DB_USER="root"
DB_PASS="MyHardPassword123!@#"
DB_NAME="game_db"

TABLES=$(mysql -h "$DB_HOST" -u "$DB_USER" -p"$DB_PASS" "$DB_NAME" -N -B -e "SHOW TABLES;")

for T in $TABLES; do
    echo ""
    echo "############################################################"
    echo "###  TABLE: $T"
    echo "############################################################"
    
    mysql -h "$DB_HOST" -u "$DB_USER" -p"$DB_PASS" "$DB_NAME" -t -e "DESCRIBE $T;"
done