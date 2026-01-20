#pragma once

#include <string>
#include <cstdint>
#include <vector>

class GameLogic;

class ICommand
{
public:
    virtual ~ICommand() = default;
    virtual void Execute(GameLogic& logic) = 0;
};

class RegisterCommand : public ICommand {
public:
    RegisterCommand(uint32_t sessionId, std::string username, std::string password)
        : sessionId_(sessionId), username_(std::move(username)), password_(std::move(password)) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
    std::string username_;
    std::string password_;
};

class LoginCommand : public ICommand {
public:
    LoginCommand(uint32_t sessionId, std::string username, std::string password)
        : sessionId_(sessionId), username_(std::move(username)), password_(std::move(password)) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
    std::string username_;
    std::string password_;
};

class LogoutCommand : public ICommand {
public:
    LogoutCommand(uint32_t sessionId, std::string username)
        : sessionId_(sessionId), username_(std::move(username)) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
    std::string username_;
};

class EnterRoomCommand : public ICommand {
public:
    EnterRoomCommand(uint32_t sessionId, int32_t roomId)
        : sessionId_(sessionId), roomId_(roomId) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
    int32_t roomId_;
};

class LeaveRoomCommand : public ICommand {
public:
    LeaveRoomCommand(uint32_t sessionId)
        : sessionId_(sessionId) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
};

class MoveCommand : public ICommand {
public:
    MoveCommand(uint32_t sessionId, float vx, float vy)
        : sessionId_(sessionId), vx_(vx), vy_(vy) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
    float vx_;
    float vy_;
};

class ChatCommand : public ICommand {
public:
    ChatCommand(uint32_t sessionId, std::string message)
        : sessionId_(sessionId), message_(std::move(message)) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
    std::string message_;
};

class CreateRoomCommand : public ICommand {
public:
    CreateRoomCommand(uint32_t sessionId, std::string title)
        : sessionId_(sessionId), title_(std::move(title)) {}

    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
    std::string title_;
};

class RoomListCommand : public ICommand {
public:
    RoomListCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

private:
    uint32_t sessionId_;
};

class UpgradeCommand : public ICommand {
public:
    UpgradeCommand(uint32_t sessionId, int type) 
        : sessionId_(sessionId), type_(type) {}
    void Execute(GameLogic& logic) override;
private:
    uint32_t sessionId_;
    int type_;
};