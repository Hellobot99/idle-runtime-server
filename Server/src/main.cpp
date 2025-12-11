// Server/src/main.cpp
#include <iostream>
#include <boost/asio.hpp> // Boost 잘 잡히나 테스트

int main()
{
    boost::asio::io_context io;
    std::cout << "Game Server is running! (Boost & CMake configured)" << std::endl;
    return 0;
}