#pragma once

#include <iomanip>
#include <memory>
#include <sstream>
#include <vector>

#include "Process.h"

class Process;

class Command {
public:
	enum CommandType {
		PRINT,
		DECLARE,
		ADD,
		SUBTRACT,
		SLEEP,
		FOR,
		READ,
		WRITE
	};

	Command(Process* owner, CommandType type) : owner(owner), commandType(type) {}
	CommandType getType() const { return commandType; }
	virtual void execute(int depth = 0) = 0;
	virtual bool hasFinished() const { return true; }
	virtual std::unique_ptr<Command> clone() const = 0;
	virtual ~Command() = default;

protected:
	CommandType commandType;
	Process* owner;
};



class PrintCommand : public Command {
private:
	std::string message;
	std::unique_ptr<Command> clone() const override;

public:
	PrintCommand(Process* owner, const std::string& message);
	void execute(int depth = 0) override;
};



class DeclareCommand : public Command {
private:
	std::string name;
	std::uint16_t value;
	std::unique_ptr<Command> clone() const override;

public:
	DeclareCommand(Process* owner, const std::string& name, std::uint16_t value);
	void execute(int depth = 0) override;
};



class AddCommand : public Command {
private:
	std::string var1, var2, var3;
	std::unique_ptr<Command> clone() const override;

public:
	AddCommand(Process* owner, const std::string& var1, const std::string& var2, const std::string& var3);
	void execute(int depth = 0) override;
};



class SubtractCommand : public Command {
private:
	std::string var1, var2, var3;
	std::unique_ptr<Command> clone() const override;

public:
	SubtractCommand(Process* owner, const std::string& var1, const std::string& var2, const std::string& var3);
	void execute(int depth = 0) override;
};



class SleepCommand : public Command {
private:
	std::uint8_t X;
	std::unique_ptr<Command> clone() const override;

public:
	SleepCommand(Process* owner, std::uint8_t X);
	void execute(int depth = 0) override;
	bool hasFinished() const;
};



class ForCommand : public Command {
private:
	std::vector<std::unique_ptr<Command>> instructions;
	std::vector<std::unique_ptr<Command>> originalInstructions;
	std::uint64_t currentIndex = 0;
	std::uint64_t currentRepeat = 0;
	std::uint64_t repeatCount;
	bool iterationLogged = false;
	std::unique_ptr<Command> clone() const override;

public:
	ForCommand(Process* owner, std::vector<std::unique_ptr<Command>>&& instr, uint64_t repeat);
	void execute(int depth = 0) override;
	bool hasFinished() const;
};



class ReadCommand : public Command {
private:
	std::string var;
	std::uint32_t memoryAddress;
	std::unique_ptr<Command> clone() const override;

public:
	ReadCommand(Process* owner, const std::string var, std::uint32_t memoryAddress);
	void execute(int depth = 0) override;
};



class WriteCommand : public Command {
private:
	std::uint32_t memoryAddress;
	std::string value;
	std::unique_ptr<Command> clone() const override;
public:
	WriteCommand(Process* owner, std::uint32_t memoryAddress, std::string value);
	void execute(int depth = 0) override;
};