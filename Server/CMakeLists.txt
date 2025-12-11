cmake_minimum_required(VERSION 3.14)
project(GameServer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
# [롤백] 우분투에 깔린 기본 Protobuf 찾아라
find_package(Protobuf REQUIRED)
find_package(Boost REQUIRED)

include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${Protobuf_INCLUDE_DIRS} # 시스템 경로 사용
    ${Boost_INCLUDE_DIRS}
)

file(GLOB_RECURSE SOURCES "src/*.cpp")
file(GLOB_RECURSE PROTO_SOURCES "src/Gen/*.cc")

add_executable(GameServer ${SOURCES} ${PROTO_SOURCES})

target_link_libraries(GameServer PRIVATE
    Threads::Threads
    ${Protobuf_LIBRARIES} # 복잡한 타겟 이름 대신 변수 사용
    Boost::headers
)