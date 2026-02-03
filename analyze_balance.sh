#!/bin/bash
# 밸런스 로그 분석 스크립트

DB_HOST="db"
DB_NAME="game_db"
DB_USER="root"
DB_PASS="MyHardPassword123!@#"

echo "========================================"
echo "📊 밸런스 로그 분석 리포트"
echo "========================================"

mysql -h $DB_HOST -u$DB_USER -p$DB_PASS $DB_NAME <<EOF

-- 1. 효율 캡 도달 통계
SELECT '=== 효율 캡 도달 현황 ===' as '';
SELECT
    warning_type as '경고 타입',
    COUNT(*) as '발생 횟수',
    COUNT(DISTINCT user_id) as '영향받은 플레이어'
FROM balance_warning_log
GROUP BY warning_type
ORDER BY COUNT(*) DESC;

-- 2. 레벨별 평균 CPS (최근 24시간)
SELECT '=== 레벨별 평균 CPS ===' as '';
SELECT
    player_level as '레벨',
    ROUND(AVG(final_cps), 2) as '평균 CPS',
    ROUND(MAX(final_cps), 2) as '최대 CPS',
    COUNT(DISTINCT user_id) as '플레이어 수'
FROM balance_cps_log
WHERE created_at >= DATE_SUB(NOW(), INTERVAL 24 HOUR)
GROUP BY player_level
ORDER BY player_level;

-- 3. 레벨업 진행 현황
SELECT '=== 레벨 분포 ===' as '';
SELECT
    CASE
        WHEN new_level <= 10 THEN '1-10'
        WHEN new_level <= 20 THEN '11-20'
        WHEN new_level <= 30 THEN '21-30'
        WHEN new_level <= 50 THEN '31-50'
        WHEN new_level <= 75 THEN '51-75'
        ELSE '76-100'
    END as '레벨 구간',
    COUNT(DISTINCT user_id) as '플레이어 수'
FROM player_levelup_log
GROUP BY
    CASE
        WHEN new_level <= 10 THEN '1-10'
        WHEN new_level <= 20 THEN '11-20'
        WHEN new_level <= 30 THEN '21-30'
        WHEN new_level <= 50 THEN '31-50'
        WHEN new_level <= 75 THEN '51-75'
        ELSE '76-100'
    END;

-- 4. 툴 거래 통계
SELECT '=== 툴 등급별 거래 ===' as '';
SELECT
    tool_grade as '등급',
    SUM(CASE WHEN transaction_type = 'BUY' THEN 1 ELSE 0 END) as '구매',
    SUM(CASE WHEN transaction_type = 'DROP' THEN 1 ELSE 0 END) as '드랍'
FROM tool_transaction_log
GROUP BY tool_grade
ORDER BY FIELD(tool_grade, '일반', '희귀', '영웅', '전설');

-- 5. 메가코프 티어별 클리어율
SELECT '=== 메가코프 티어별 클리어 ===' as '';
SELECT
    stage_tier as '티어',
    COUNT(*) as '총 클리어',
    COUNT(DISTINCT user_id) as '플레이어 수',
    ROUND(AVG(clear_time_seconds / 60.0), 2) as '평균 소요시간(분)'
FROM megacorp_clear_log
GROUP BY stage_tier
ORDER BY stage_tier;

EOF

echo ""
echo "========================================"
echo "✅ 분석 완료!"
echo "========================================"
