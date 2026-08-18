# Idle-Runtime Server

boost.asio 기반 방치형(Idle) 멀티플레이 게임 서버입니다. 2인 팀 프로젝트로 진행한
[Project-Idle-Runtime](https://github.com/project-idle-runtime/Project-Idle-Runtime)의
**서버 부분만 떼어낸 레포**입니다 — 본인이 기획+서버를, 팀원이 Unity 클라이언트를
담당했습니다.

## 기술 스택
- C++, boost.asio (네트워크)
- Protocol Buffers (패킷 직렬화)
- MySQL (영속 데이터), Redis (캐시/Pub-Sub)
- Docker / Docker Compose (배포)
- GitHub Actions (서버 빌드 CI)

## 구성
```
Server/
 ├─ src/Network      Server, ClientSession, PacketHandler, Command
 ├─ src/Game         GameLogic, DataManager
 ├─ src/Persistence  DBConnectionPool(MySQL), RedisConnectionPool/RedisPubSub,
 │                    PersistenceManager, RateLimiter
 ├─ src/Auth         GoogleAuthHelper
 └─ src/Logging      LogManager
Common/Proto/         서버·클라 공용 패킷 정의(.proto)
```

## 1. 필수 준비 사항

- Docker Desktop
- VS Code (Dev Containers 확장 프로그램)

## 2. 프로젝트 설치

```bash
git clone git@github.com:Hellobot99/Idle-Runtime-Server.git
```

## 3. 서버 실행

1. VS Code로 이 프로젝트의 `Server` 폴더를 엽니다.
2. 왼쪽 아래의 >< (녹색 아이콘) 을 클릭하거나 F1 키를 눌러 `Dev Containers: Reopen in Container` 를 선택합니다. 초기 실행 시 도커 이미지를 다운로드하느라 시간이 조금 걸릴 수 있습니다.
3. VS Code 터미널이 `vscode@...` (리눅스 환경)으로 바뀌었는지 확인합니다.
4. 아래 명령어로 서버를 빌드하고 실행합니다.

```bash
cd ..
./run_server.sh
```

```bash
# run_server.sh 권한이 없다고 뜰 시
chmod +x run_server.sh
```

- 서버가 정상 실행되면 `Game Server is running...` 로그가 출력됩니다.

## Protobuf 패킷 수정이 필요할 시

1. `Common/Proto/Protocol.proto` 파일을 수정합니다.
2. VS Code(Dev Container) 터미널에서 다음 명령어를 입력합니다.

```bash
make proto
```

## 참고
- Unity 클라이언트를 포함한 원본 팀 프로젝트는
  [project-idle-runtime/Project-Idle-Runtime](https://github.com/project-idle-runtime/Project-Idle-Runtime)에
  있습니다 (팀원 소유 자산이 섞여 있어 비공개일 수 있음).
