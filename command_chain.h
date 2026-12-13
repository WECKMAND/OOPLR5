#pragma once

#include "commands.h"

#include <iosfwd>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>


//UnknownCommandError — команда вообще не распознана
//InvalidCommandArgumentsError — команда известна, но аргументы неверны
class CommandInputError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class UnknownCommandError final : public CommandInputError {
public:
    using CommandInputError::CommandInputError;
};

class InvalidCommandArgumentsError final : public CommandInputError {
public:
    using CommandInputError::CommandInputError;
};

//разбирает строку на токены
std::vector<std::string> tokenize_command(const std::string& line);

//справка по грамматике и ошибкам
std::string shop_help_text();

class CommandHandler {
public:
    CommandHandler(Application& app, std::ostream& out);
    virtual ~CommandHandler() = default;

    void set_next(std::shared_ptr<CommandHandler> next);

    std::unique_ptr<Command> handle(const std::vector<std::string>& tokens);

protected:
    virtual std::unique_ptr<Command> handle_tokens(
        const std::vector<std::string>& tokens) = 0;

    Application& app_;
    std::ostream& out_;

private:
    std::shared_ptr<CommandHandler> next_;
};

class CommandChain {
public:
    CommandChain(Application& app, std::ostream& out);

    std::unique_ptr<Command> parse(const std::string& line) const;

private:
    std::shared_ptr<CommandHandler> head_;
};
