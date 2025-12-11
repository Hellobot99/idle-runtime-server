// Server/src/main.cpp
#include <iostream>
#include <boost/asio.hpp>
#include "Gen/Protocol.pb.h" // 방금 만든 프로토파일 헤더 포함

int main()
{
    // 1. 프로토버프 테스트
    Protocol::C_Login loginPkt;
    loginPkt.set_user_id("UnityUser");
    loginPkt.set_password("1234");

    std::cout << "[Test] Login Packet Created!" << std::endl;
    std::cout << "ID: " << loginPkt.user_id() << std::endl;
    std::cout << "PW: " << loginPkt.password() << std::endl;

    // 2. Boost.Asio 테스트
    boost::asio::io_context io;
    std::cout << "[Test] Boost.Asio is ready!" << std::endl;

    return 0;
}