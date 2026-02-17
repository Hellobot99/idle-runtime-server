@echo off
echo ==========================================
echo [Android ADB Reverse Tethering Tool]
echo ==========================================
echo.

:: 1. 유니티 ADB 경로로 이동 (사용자 경로 반영)
cd /d "C:\Program Files\Unity\Hub\Editor\6000.2.8f1\Editor\Data\PlaybackEngines\AndroidPlayer\SDK\platform-tools"

:: 2. 연결된 기기 확인 (제대로 연결됐나 확인용)
echo [1] Checking connected devices...
adb devices
echo.

:: 3. 포트 리버스 설정 (7777 -> 7777)
echo [2] Setting up reverse port (7777 -> 7777)...
adb reverse tcp:7777 tcp:7777

:: 4. 결과 확인
echo.
echo [3] Current Reverse List:
adb reverse --list

echo.
echo ==========================================
echo       Setting Complete! (Success)
echo ==========================================
pause