#pragma once
#include <string>
#include <unordered_set>
#include <cstddef>
#include "Protocol.h"
#include <deque>

struct Message
{
    ResponseType type;
    std::string payload;
};

class Room
{
private:
    std::string roomName;
    std::unordered_set<std::string> members;
    std::deque<Message> history;
    std::size_t historyBytes = 0;

public:

    // constructor ---------------------------------------
    Room(const std::string& roomName)
        : roomName(roomName)
    {
    }

    // getters  ---------------------------------------
    const std::size_t getMemberCount() const
    {
        return members.size();
    }

    const std::string getRoomName() const
    {
        return this->roomName;
    }

    const std::deque<Message>& getHistory() const
    {
        return history;
    }

    const std::unordered_set<std::string>& getMembers() const
    {
        return members;
    }

    // mutators ---------------------------------------
    bool addMember(const std::string& id)
    {
        return members.insert(id).second;
    }

    bool removeMember(const std::string& id)
    {
        return members.erase(id);
    }

    void addMessage(ResponseType type, const std::string& payload)
    {
        // limit room history to prevent excessive memory usage
        const std::size_t maxMessages = 100;
        const std::size_t maxBytes = 20 * 1024 * 1024;
        const std::size_t messageBytes = payload.size() + 1;

        if(messageBytes > maxBytes)
            return;

        // remove oldest messages until there is space for the new message
        while(!history.empty() && (history.size() >= maxMessages || historyBytes + messageBytes > maxBytes))
        {
            historyBytes -= history.front().payload.size() + 1;
            history.pop_front();
        }

        // store message and update history size
        history.push_back({type, payload});
        historyBytes += messageBytes;
    }

};