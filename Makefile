# 경로 설정 (본인 폴더 구조에 맞게 수정 가능)
PROTO_SRC_DIR = Common/Proto
SERVER_GEN_DIR = Server/src/Gen

# 사용할 컴파일러
PROTOC = protoc

# 1. Protobuf 컴파일 (C++)
# 원래 팀 프로젝트(Unity 클라 포함)에서는 같은 .proto로 C# 코드도 같이
# 생성했지만, 이 레포는 서버만 떼어낸 버전이라 C++ 생성만 남겼다.
proto:
	@echo "📂 Creating generate directories..."
	@mkdir -p $(SERVER_GEN_DIR)
	@echo "🚀 Compiling Protobuf..."
	$(PROTOC) -I=$(PROTO_SRC_DIR) --cpp_out=$(SERVER_GEN_DIR) $(PROTO_SRC_DIR)/*.proto
	@echo "✅ Protobuf generation complete!"

# 2. Docker Compose 실행 (서버 & DB 켜기)
up:
	@echo "🐳 Starting Docker services..."
	docker-compose up -d

# 3. Docker Compose 종료
down:
	@echo "🛑 Stopping Docker services..."
	docker-compose down

# 4. 서버 빌드 (로컬/컨테이너 내부용)
server-build:
	@echo "🔨 Building Server..."
	cd Server && mkdir -p build && cd build && cmake .. && make

# 5. 청소
clean:
	rm -rf $(SERVER_GEN_DIR)/* Server/build