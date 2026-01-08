# 서버 실행 방법

## 1. 필수 준비 사항

- 깃 허브
- Docker Desktop
- VS Code (Dev Containers 확장 프로그램 설치 까지)

## 2. 프로젝트 설치

```bash
git clone git@github.com:project-idle-runtime/Project-Idle-Runtime.git
```

## 3. 서버 실행

1. VS Code로 Project-Idle-Runtime/Server 폴더를 엽니다.

2. 왼쪽 아래의 >< (녹색 아이콘) 을 클릭하거나 F1 키를 눌러 Dev Containers: Reopen in Container 를 선택합니다. 초기 실행 시 도커 이미지를 다운로드하느라 시간이 조금 걸릴 수 있습니다.

3. VS Code 터미널이 vscode@... (리눅스 환경)으로 바뀌었는지 확인합니다.

4. 아래 명령어로 서버를 빌드하고 실행합니다.

```bash
cd ..
./run_server.sh
```

```bash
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

# 클라이언트(Unity)

## 환경 세팅과 테스트 씬 실행

1. Unity Hub 설치 및 실행

2. `Projects - Adds`, Client 폴더 선택하여 추가

3. 추가된 프로젝트를 클릭하여 보이는 Install `Version 6000.2.8f1`버튼 클릭 후, Android 관련 선택지 및 Windows Build Support 선택 후 설치

4. 에디터가 실행되면 테스트를 시작하고자 하는 씬에서 플레이(▶)

## 실행 옵션 및 로컬 데이터 저장

- 게임 시작 시 세팅은 `/Scriptable Object` 폴더의 에셋 파일에서 설정(네트워크 설정 등)

- 추후 작성될 가변 데이터(json 등)는 `Application.persistentDataPath`(Windows의 경우, `C:\Users\[사용자 이름]\AppData\LocalLow\[회사 이름]\[게임 이름]`) 등 사용
