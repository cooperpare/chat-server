#include <iostream>
#include <ixwebsocket/IXWebSocketServer.h>
#include <ixwebsocket/IXNetSystem.h>
#include "server.h"

int main()
{
    ix::initNetSystem();
    int exitCode = 0;

    {
        ix::WebSocketServer server(8080);

        server.setOnConnectionCallback(handleConnection);

        auto result = server.listen();

        if(result.first)
        {
            server.start();
            std::cout << "\nServer is running\n";

            std::cout << "Press Enter to stop the server.\n";
            std::cin.get();

            server.stop();
        }
        else
        {
            std::cout << "\nListening failed: " << result.second << std::endl;
            exitCode = -1;
        }

    }

    ix::uninitNetSystem();
    return exitCode;
}