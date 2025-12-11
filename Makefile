# 경로 설정 (본인 폴더 구조에 맞게 수정 가능)
PROTO_SRC_DIR = Common/Proto
SERVER_GEN_DIR = Server/src/Gen
CLIENT_GEN_DIR = Client/Assets/Scripts/Network/Gen

# 사용할 컴파일러
PROTOC = protoc

# 1. Protobuf 컴파일 (C++ 및 C# 동시 생성)
proto:
	@echo "📂 Creating generate directories..."
	@mkdir -p $(SERVER_GEN_DIR)
	@mkdir -p $(CLIENT_GEN_DIR)
	@echo "🚀 Compiling Protobuf..."
	$(PROTOC) -I=$(PROTO_SRC_DIR) --cpp_out=$(SERVER_GEN_DIR) $(PROTO_SRC_DIR)/*.proto
	$(PROTOC) -I=$(PROTO_SRC_DIR) --csharp_out=$(CLIENT_GEN_DIR) $(PROTO_SRC_DIR)/*.proto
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
	rm -rf $(SERVER_GEN_DIR)/* $(CLIENT_GEN_DIR)/* Server/build