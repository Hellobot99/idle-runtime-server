cmake_minimum_required(VERSION 3.14)
project(GameServer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

find_package(Protobuf REQUIRED)
find_package(Boost REQUIRED)

find_path(MYSQL_CONN_INCLUDE_DIR mysql_driver.h
    PATHS /usr/include/cppconn /usr/local/include/cppconn
)

find_path(HIREDIS_INCLUDE_DIR hiredis/hiredis.h)
find_library(HIREDIS_LIB hiredis)

find_package(CURL REQUIRED)

include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${Protobuf_INCLUDE_DIRS}
    ${Boost_INCLUDE_DIRS}
    ${MYSQL_CONN_INCLUDE_DIR}
    ${HIREDIS_INCLUDE_DIR}
    ${CURL_INCLUDE_DIRS}
)

file(GLOB_RECURSE SOURCES "src/*.cpp")
file(GLOB_RECURSE PROTO_SOURCES "src/Gen/*.cc")

add_executable(GameServer ${SOURCES} ${PROTO_SOURCES})

target_link_libraries(GameServer PRIVATE
    Threads::Threads
    ${Protobuf_LIBRARIES}
    Boost::headers
    mysqlcppconn
    hiredis
    CURL::libcurl
)

# 빌드 후 config.ini 자동 복사
add_custom_command(TARGET GameServer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/config.ini
        ${CMAKE_BINARY_DIR}/config.ini
    COMMENT "Copying config.ini to build directory"
)