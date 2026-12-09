#include "server.h"
#include "User.h"
#include "Protocol.h"
#include "Room.h"
#include <iostream>
#include <unordered_map>
#include <mutex>
#include <string>
#include <cctype>
#include <cstdint>
#include <vector>

static std::unordered_map<std::string, User> userData;
static std::unordered_map<std::string, Room> roomData;
static std::mutex serverMutex;
static std::mutex messageMutex;
static std::mutex logMutex;

void logMessage(const std::string& message) // handles mutex issues when printing output to the console
{
    std::lock_guard<std::mutex> lock(logMutex);
    std::cout << message << std::endl;
}

std::string fullToLower(std::string str) // makes a full string lowercase for comparison
{
    for (auto& c : str)
    {
        c = std::tolower(static_cast<unsigned char>(c));
    }

    return str;
}

bool isValidName(const std::string& userName)   // valid names are letters only and length 1-24
{
    if(userName.empty() || userName.size() > 24)
        return false;

    for (const unsigned char c : userName)
    {
        if(!std::isalpha(c))
            return false;
    }

    return true;
}

bool isDuplicateUser(const std::string& userName, const std::string& id)
{
    std::string lowUser = fullToLower(userName);

    for (const auto& user : userData)
    {
        if(user.second.getUserID() != id && fullToLower(user.second.getUserName()) == lowUser)
            return true;
    }

    return false;
}

bool isValidImage(const std::string& payload)
{
    if(payload.empty())
        return false;

    if(payload.size() > 5 * 1024 * 1024)
        return false;

    // check png signature
    if(payload.size() >= 8 && payload.compare(0, 8, "\x89\x50\x4E\x47\x0D\x0A\x1A\x0A") == 0)
        return true;

    // check jpeg signature
    if(payload.size() >= 3 && payload.compare(0, 3, "\xFF\xD8\xFF") == 0)
        return true;

    return false;
}

bool sendResponse(ix::WebSocket& websocket, ResponseType opcode, const std::string& payload)
{
    std::string packet;

    packet.push_back(static_cast<char>(opcode));
    packet.append(payload);

    auto result = websocket.sendBinary(packet); // send the built binary packet to the client

    if(!result.success)
    {
        if(result.compressionError)
            logMessage("Failed to send packet: Compression error.");
        else
            logMessage("Failed to send packet.");

        return false;
    }

    return true;
}

void broadcastMessage(const std::string& id, ResponseType responseType, const std::string& payload, ix::WebSocket& websocket)
{
    std::lock_guard<std::mutex> messageLock(messageMutex);

    ResponseType response = ResponseType::Error;
    std::string responsePayload;

    std::vector<std::shared_ptr<ix::WebSocket>> recipients;

    {
        std::lock_guard<std::mutex> lock(serverMutex); // lock and auto unlock at end of scope

        auto userIt = userData.find(id);

        if(userIt != userData.end() && !userIt->second.getUserName().empty())
        {
            auto roomIt = roomData.find(userIt->second.getCurrentRoom());

            if(roomIt != roomData.end()) // check that room exists
            {
                response = responseType;

                std::string userName = userIt->second.getUserName();

                // encode payload containing username length, username, and message
                responsePayload.push_back(static_cast<char>(userName.size()));
                responsePayload.append(userName);
                responsePayload.append(payload);

                // store message in room history
                roomIt->second.addMessage(responseType, responsePayload);

                // collect connections for all members of the room so we can release the mutex before broadcasting
                for(const auto& memberID : roomIt->second.getMembers())
                {
                    auto memberIt = userData.find(memberID);

                    if(memberIt != userData.end())
                    {
                        auto socket = memberIt->second.getConnection().lock();

                        if(socket)
                        {
                            recipients.push_back(socket);
                        }
                    }
                }
            }
            else
            {
                responsePayload = "You must join a room before sending messages.";
            }
        }
        else
        {
            responsePayload = "You must set a username before sending messages.";
        }
    }

    if(response == ResponseType::Error) // send errors only to the requesting client rather than the entire room
    {
        sendResponse(websocket, response, responsePayload);
    }
    else
    {
        for(const auto& socket : recipients) // broadcast message to all of the room members
        {
            sendResponse(*socket, response, responsePayload);
        }
    }
}

void handleRequest(const std::string& id, RequestType opcode, const std::string& payload, ix::WebSocket& websocket)
{
    switch(opcode)
    {
        case RequestType::SetUsername:
        {

            ResponseType response = ResponseType::Error;
            std::string responsePayload;

            if(isValidName(payload))
            {
                std::lock_guard<std::mutex> lock(serverMutex); // lock and auto unlock at end of scope

                if(!isDuplicateUser(payload, id))
                {
                    auto it = userData.find(id);

                    if(it != userData.end()) // ensure the id actually exists before accessing it
                    {
                        if(it->second.getUserName() != "")
                            responsePayload = "Username changed.";
                        else
                            responsePayload = "Username set.";

                        it->second.setUserName(payload);
                        response = ResponseType::Success;

                        logMessage("\nUsername for ID " + id + ": " + it->second.getUserName());
                    }
                    else
                    {
                        responsePayload = "User does not exist.";
                        logMessage("\nUser does not exist.");
                    }
                }
                else
                {
                    responsePayload = "Username already taken.\n";
                    logMessage("\nUsername already taken.");
                }

            }
            else
            {
                responsePayload = "Invalid username.";
                logMessage("\nInvalid username.");
            }

            sendResponse(websocket, response, responsePayload);

            break;
        }

        case RequestType::ListRooms:
        {
            std::string responsePayload;
            {
                std::lock_guard<std::mutex> lock(serverMutex); // lock and auto unlock at end of scope

                for (const auto& room : roomData)
                {
                    std::string name = room.second.getRoomName();

                    responsePayload.push_back(static_cast<char>(name.size())); // encode name length as a single byte, and the name after its length
                    responsePayload.append(name);
                }
            }

            logMessage("\nListed rooms.");
            sendResponse(websocket, ResponseType::RoomList, responsePayload);

            break;
        }

        case RequestType::CreateRoom:
        {
            ResponseType response = ResponseType::Error;
            std::string responsePayload;

            std::string roomKey = fullToLower(payload);

            if(isValidName(payload))
            {
                std::lock_guard<std::mutex> lock(serverMutex);

                if(roomData.size() >= 10) // max 10 rooms
                {
                    responsePayload = "Maximum room limit reached.";
                }
                else if(roomData.find(roomKey) == roomData.end())   // check for duplicate room name
                {
                    auto it = userData.find(id);

                    if(it != userData.end() && !it->second.getUserName().empty())    // ensure creator has username 
                    {
                        roomData.try_emplace(roomKey, payload);
                        response = ResponseType::Success;
                        responsePayload = "Room created.";
                        logMessage("\nRoom created.");
                    }
                    else
                    {
                        responsePayload = "You must create a username before creating a room.";
                        logMessage("\nUnknown user attemped to create a room");
                    }
                }
                else
                {
                    responsePayload = "Room name already taken.";
                    logMessage("\nUser attemped to create duplicate room name");
                }
            }
            else
            {
                responsePayload = "Invalid room name.";
                logMessage("\nInvalid room name.");
            }

            sendResponse(websocket, response, responsePayload);

            break;
        }

        case RequestType::JoinRoom:
        {
            ResponseType response = ResponseType::Error;
            std::string responsePayload;
            std::deque<Message> history;

            std::lock_guard<std::mutex> messageLock(messageMutex); // prevents broadcasts from interrupting room history delivery

            {
                std::lock_guard<std::mutex> lock(serverMutex); // lock and auto unlock at end of scope

                auto userIt = userData.find(id);

                if(userIt != userData.end() && !userIt->second.getUserName().empty()) // check that user exists and is not empty
                {
                    std::string roomKey = fullToLower(payload);
                    auto roomIt = roomData.find(roomKey);

                    if(roomIt != roomData.end()) //check that room exists
                    {
                        std::string oldRoom = userIt->second.getCurrentRoom();

                        if(oldRoom != roomKey) // check if user is switching rooms
                        {
                            auto oldRoomIt = roomData.find(oldRoom);

                            if(oldRoomIt != roomData.end())
                            {
                                oldRoomIt->second.removeMember(id); // if so, remove from current room and continue to add to new room
                            }
                        }

                        roomIt->second.addMember(id);
                        userIt->second.setCurrentRoom(roomKey);

                        history = roomIt->second.getHistory(); // copy room history

                        response = ResponseType::Success;
                        responsePayload = "Room joined.";
                    }
                    else
                    {
                        responsePayload = "Room does not exist.";
                    }
                }
                else
                {
                    responsePayload = "You must set a username before joining a room.";
                }
            }

            if(response == ResponseType::Success)
            {
                for(const auto& message : history)
                {
                    std::string historyPayload;

                    historyPayload.push_back(static_cast<char>(message.type));
                    historyPayload.append(message.payload);

                    if(!sendResponse(websocket, ResponseType::RoomHistory, historyPayload)) // check that response is sent successfully
                    {
                        response = ResponseType::Error;
                        responsePayload = "Failed to send room history.";
                        break;
                    }
                }
            }

            sendResponse(websocket, response, responsePayload);

            break;
        }

        case RequestType::SendText:
        {
            if(!payload.empty() && payload.size() <= 4096)
            {
                broadcastMessage(id, ResponseType::TextMessage, payload, websocket);
            }
            else
            {
                sendResponse(websocket, ResponseType::Error, "Invalid message length.");
            }

            break;
            
        }

        case RequestType::SendImage:
        {
            if(isValidImage(payload))
            {
                broadcastMessage(id, ResponseType::ImageMessage, payload, websocket);
            }
            else
            {
                sendResponse(websocket, ResponseType::Error, "Invalid image.");
            }

            break;
        }

        case RequestType::ListOnlineUsers:
        {
            std::string responsePayload;

            {
                std::lock_guard<std::mutex> lock(serverMutex); // lock and auto unlock at end of scope

                for (const auto& user : userData)
                {
                    auto userName = user.second.getUserName();

                    if(userName != "") // list all users who have created a username. this excludes users who have connected to the server but are yet to create a username
                    {
                        responsePayload.push_back(static_cast<char>(userName.size()));
                        responsePayload.append(userName);
                    }
                }
            }

            sendResponse(websocket, ResponseType::UserList, responsePayload);

            break;
        }

        default:
        {
            logMessage("\nInvalid opcode.");
            sendResponse(websocket, ResponseType::Error, "Invalid opcode.");
            break;
        }

    }
}

void handleClient(std::shared_ptr<ix::ConnectionState> connectionState, ix::WebSocket& webSocket, const ix::WebSocketMessagePtr& msg, std::weak_ptr<ix::WebSocket> connection)
{
    std::string id = connectionState->getId();

    switch(msg->type)
    {
        case ix::WebSocketMessageType::Open:
        {

            logMessage("\nNew connection opened with ID: " + id);

            std::lock_guard<std::mutex> lock(serverMutex); // lock and auto unlock at end of scope
            userData.try_emplace(id, id, "", "", connection); // access map and create user
            logMessage("Total users connected: " + std::to_string(userData.size()));

            break;
        }

        case ix::WebSocketMessageType::Message:
        {
            if(msg->str.size() > 5 * 1024 * 1024 + 1)
            {
                sendResponse(webSocket, ResponseType::Error, "Packet too large.");
                break;
            }

            if(msg->binary && !msg->str.empty())
            {
                std::uint8_t opcode = msg->str[0];
                RequestType request = static_cast<RequestType>(opcode);
                std::string payload = msg->str.substr(1);

                handleRequest(id, request, payload, webSocket);
            }


            break;
        }

        case ix::WebSocketMessageType::Close:
        {
            std::lock_guard<std::mutex> lock(serverMutex); // lock and auto unlock at end of scope

            logMessage("\nClosing connection with ID: " + id);

            auto userIt = userData.find(id);

            if(userIt != userData.end()) // ensure the id actually exists before accessing it
            {
                std::string userName = userIt->second.getUserName();

                auto roomIt = roomData.find(userIt->second.getCurrentRoom());

                if(roomIt != roomData.end())
                {
                    roomIt->second.removeMember(id);
                }
                
                userData.erase(userIt);

                logMessage("Successfully removed user: " + userName);
                logMessage("Total users connected: " + std::to_string(userData.size()));
            } 

            break;
        }

        case ix::WebSocketMessageType::Error:
        {
            logMessage("Connection error for ID " + id + ": " + msg->errorInfo.reason);
            break;
        }

        default:
        {
            break;
        }

    }
}

void handleConnection(std::weak_ptr<ix::WebSocket> connection, std::shared_ptr<ix::ConnectionState> connectionState) // adapted from IXWebSocket docs
{
    auto socket = connection.lock();

    if(socket)
    {
        socket->setPingInterval(30);    // automatically detects unexpected disconnections

        socket->setOnMessageCallback(
            [connection, connectionState](const ix::WebSocketMessagePtr& msg)
            {
                auto ws = connection.lock();

                if(ws)
                {
                    handleClient(connectionState, *ws, msg, connection);
                }
            }
        );
    }
}