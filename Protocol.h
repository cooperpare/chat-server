#pragma once
#include <cstdint>

enum class RequestType : std::uint8_t
{
    SetUsername = 0x01,
    ListRooms = 0x02,
    CreateRoom = 0x03,
    JoinRoom = 0x04,
    SendText = 0x05,
    SendImage = 0x06,
    ListOnlineUsers = 0x07
};

enum class ResponseType : std::uint8_t  // 0x80 is equal to 128, so our requests and responses are split evenly into two groups (0-127, 128-255)
{
    Success = 0x80,
    Error = 0x81,
    RoomList = 0x82,
    UserList = 0x83,
    TextMessage = 0x84,
    ImageMessage = 0x85,
    RoomHistory = 0x86
};