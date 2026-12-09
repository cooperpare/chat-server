#pragma once
#include <memory>
#include <ixwebsocket/IXWebSocketServer.h>

void handleConnection(std::weak_ptr<ix::WebSocket> connection, std::shared_ptr<ix::ConnectionState> connectionState);