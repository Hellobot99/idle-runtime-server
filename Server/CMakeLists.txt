cmake_minimum_required(VERSION 3.14)
project(GameServer CXX)

# 경고 메시지(CMP0167) 끄기 위해 정책 설정 (최신 CMake 호환용)
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

# 1. C++ 표준 설정
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 2. 필수 라이브러리 찾기
find_package(Threads REQUIRED)

# [수정됨] COMPONENTS system 삭제 -> 그냥 Boost 전체를 찾게 함
find_package(Boost REQUIRED) 
find_package(Protobuf REQUIRED)

# 3. 헤더 파일 경로 설정
include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${Protobuf_INCLUDE_DIRS}
    ${Boost_INCLUDE_DIRS} # [추가됨] Boost 헤더 경로 명시
)

# 4. 소스 파일 모으기
file(GLOB_RECURSE SOURCES "src/*.cpp")
file(GLOB_RECURSE PROTO_SOURCES "src/Gen/*.cc")

# 5. 실행 파일 만들기
add_executable(GameServer ${SOURCES} ${PROTO_SOURCES})

# 6. 라이브러리 연결
target_link_libraries(GameServer PRIVATE
    Threads::Threads
    protobuf::libprotobuf
    Boost::headers  # [수정됨] Boost::system 대신 Boost::headers 사용
)

# (선택) 컴파일 경고 옵션
if(MSVC)
    target_compile_options(GameServer PRIVATE /W4)
else()
    target_compile_options(GameServer PRIVATE -Wall -Wextra)
endif()