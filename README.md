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

## 환경 세팅

1. Unity Hub 설치 및 실행
2. `Projects - Adds`, Client 폴더 선택하여 추가
3. 프로젝트를 클릭하여 보이는 Install `Version 6000.2.8f1`. Android 및 Windows Build Support 선택하여 설치 후, 프로젝트 실행

## 테스팅

1. 아래 실행 옵션에서 필요한 세팅(isLocal/ServerAddr 등)
2. `Assets/Scene/MainScenes/0.App` 씬 진입하여, 플레이(상단 ▶아이콘, Ctrl+P)

## 실행 옵션 및 로컬 데이터 저장

- 실행 옵션 -  `Assets/ScriptableObject/*Config` (네트워크, 오디오 등)

- 게임 데이터 - `Assets/GameDatas/*.tsv` (Sheet Exported)

## 외부 유료 에셋 서브모듈 업데이트

1. 수동 업데이트

```
git submodule update --init --recursive
```

2. ~~한 번 설정 해 두면 git pull 시에 함께 업데이트하는 로컬 세팅~~(작동 안 하는 듯한 느낌...)

```
git config submodule.recurse true
```
