#pragma once
#include <string>
#include <memory>
#include <ixwebsocket/IXWebSocket.h>

class User
{
private:
    std::string userID;
    std::string userName;
    std::string currentRoom;
    std::weak_ptr<ix::WebSocket> connection;

public:

    // constructor ---------------------------------------
    User(std::string userID, std::string userName, std::string currentRoom, std::weak_ptr<ix::WebSocket> connection)
        : userID(userID), userName(userName), currentRoom(currentRoom), connection(connection)
    {
    }

    // getters ---------------------------------------
    std::string getUserID() const
    {
        return userID;
    }

    std::string getUserName() const
    {
        return userName;
    }

    std::string getCurrentRoom() const
    {
        return currentRoom;
    }

    std::weak_ptr<ix::WebSocket> getConnection() const
    {
        return connection;
    }

    // setters ---------------------------------------

    void setUserName(std::string userName)
    {
        this->userName = userName;
    }

    void setCurrentRoom(std::string currentRoom)
    {
        this->currentRoom = currentRoom;
    }

};
