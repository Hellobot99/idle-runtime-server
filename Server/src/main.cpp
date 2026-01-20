// src/main.cpp
#include <iostream>
#include <boost/asio.hpp>
#include "Network/Server.h"

Server* g_Server = nullptr;

int main()
{
    try {
        boost::asio::io_context io_context;
        
        g_Server = new Server(2, 2);

        if (g_Server->Start(7777))
        {
            while (true) {
                std::this_thread::sleep_for(std::chrono::hours(1));
            }
        }

        delete g_Server;
        return 0;
    }
    catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << "\n";
    }

    return 0;
}