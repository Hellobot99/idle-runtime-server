# 서버 실행 방법

## 1. 필수 준비 사항

- 깃 허브
- Docker Desktop
- VS Code (Dev Containers 확장 프로그램 설치 까지)

## 2. 프로젝트 설치

```bash
git config --global core.autocrlf input
git clone git@github.com:project-idle-runtime/Project-Idle-Runtime.git
cd Project-Idle-Runtime/Server
```

## 3. 서버 실행

1. VS Code로 Project-Idle-Runtime/Server 폴더를 엽니다.

2. 왼쪽 아래의 >< (녹색 아이콘) 을 클릭하거나 F1 키를 눌러 Dev Containers: Reopen in Container 를 선택합니다. 초기 실행 시 도커 이미지를 다운로드하느라 시간이 조금 걸릴 수 있습니다.

3. VS Code 터미널이 vscode@... (리눅스 환경)으로 바뀌었는지 확인합니다.

4. 아래 명령어로 서버를 빌드하고 실행합니다.

```bash
cd ..
./run_server.sh

// run_server.sh 권한이 없다고 뜰 시
chmod +x run_server.sh
```

- 서버가 정상 실행되면 Game Server is running... 로그가 출력됩니다.


# Protobuf 패킷 수정이 필요할 시

1. Common/Proto/Protocol.proto 파일을 수정합니다.
2. VS Code(Dev Container) 터미널에서 다음 명령어를 입력합니다.

```bash
make proto
```
