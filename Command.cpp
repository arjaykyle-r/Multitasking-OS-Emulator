#include "Command.h"

PrintCommand::PrintCommand(Process* owner, const std::string& message) : Command(owner, PRINT), message(message) {}

void PrintCommand::execute(int depth) {
	if (message.find('+') != std::string::npos) {
		std::ostringstream output;
		std::string varName = message.substr(message.find_last_of('+') + 1);
		std::string msg = message.substr(0, message.find_last_of('+'));
		if (!varName.empty() && varName[0] == ' ') varName.erase(0, 1);
		uint16_t value = owner->getVariable(varName);
		output << std::string(depth * 2, ' ') << msg << value;
		owner->appendLog(output.str());
	}
	else {
		owner->appendLog(message);
	}
}

std::unique_ptr<Command> PrintCommand::clone() const {
	return std::make_unique<PrintCommand>(*this);
}



DeclareCommand::DeclareCommand(Process* owner, const std::string& name, uint16_t value) : Command(owner, DECLARE), name(name), value(value) {}

void DeclareCommand::execute(int depth) {
	owner->setVariable(name, value);
	owner->appendLog(std::string(depth * 2, ' ') + "Executing DECLARE command: variable '" + name + "' with value " + std::to_string(value));
}

std::unique_ptr<Command> DeclareCommand::clone() const {
	return std::make_unique<DeclareCommand>(*this);
}



AddCommand::AddCommand(Process* owner, const std::string& var1, const std::string& var2, const std::string& var3) : Command(owner, ADD), var1(var1), var2(var2), var3(var3) {}

void AddCommand::execute(int depth) {
	uint16_t val2 = (var2.rfind("var", 0) == 0) ? owner->getVariable(var2) : static_cast<uint16_t>(stoul(var2));
	uint16_t val3 = (var3.rfind("var", 0) == 0) ? owner->getVariable(var3) : static_cast<uint16_t>(stoul(var3));
	owner->setVariable(var1, val2 + val3);
	owner->appendLog(std::string(depth * 2, ' ') + "Executing ADD command: " + std::to_string(owner->getVariable(var1)) + " = " + std::to_string(val2) + " + " + std::to_string(val3));
}

std::unique_ptr<Command> AddCommand::clone() const {
	return std::make_unique<AddCommand>(*this);
}



SubtractCommand::SubtractCommand(Process* owner, const std::string& var1, const std::string& var2, const std::string& var3) : Command(owner, SUBTRACT), var1(var1), var2(var2), var3(var3) {}

void SubtractCommand::execute(int depth) {
	uint16_t val2 = (var2.rfind("var", 0) == 0) ? owner->getVariable(var2) : static_cast<uint16_t>(stoul(var2));
	uint16_t val3 = (var3.rfind("var", 0) == 0) ? owner->getVariable(var3) : static_cast<uint16_t>(stoul(var3));
	owner->setVariable(var1, val2 - val3);
	owner->appendLog(std::string(depth * 2, ' ') + "Executing SUBTRACT command: " + std::to_string(owner->getVariable(var1)) + " = " + std::to_string(val2) + " - " + std::to_string(val3));
}

std::unique_ptr<Command> SubtractCommand::clone() const {
	return std::make_unique<SubtractCommand>(*this);
}



SleepCommand::SleepCommand(Process* owner, uint8_t X) : Command(owner, SLEEP), X(X) {}

void SleepCommand::execute(int depth) {
	X--;
	owner->appendLog(std::string(depth * 2, ' ') + "Sleeping... " + std::to_string(X) + " tick remaining.");
}

bool SleepCommand::hasFinished() const {
	return X == 0;
}

std::unique_ptr<Command> SleepCommand::clone() const {
	return std::make_unique<SleepCommand>(*this);
}



ForCommand::ForCommand(Process* owner, std::vector<std::unique_ptr<Command>>&& instr, uint64_t repeat) : Command(owner, FOR), instructions(move(instr)), repeatCount(repeat) {
	for (const auto& cmd : instructions) {
		originalInstructions.push_back(cmd->clone());
	}
}

void ForCommand::execute(int depth) {
	if (!iterationLogged && currentIndex == 0) {
		owner->appendLog(std::string(depth * 2, ' ') + "Executing FOR loop (iteration " + std::to_string(currentRepeat + 1) + "/" + std::to_string(repeatCount) + ")");
		iterationLogged = true;
	}

	if (currentIndex < instructions.size()) {
		auto& cmd = instructions[currentIndex];
		cmd->execute(depth + 1);
		if (cmd->hasFinished()) {
			currentIndex++;
		}
	}

	if (currentIndex == instructions.size()) {
		currentIndex = 0;
		currentRepeat++;
		if (currentRepeat < repeatCount) {
			iterationLogged = false;
			instructions.clear();
			for (const auto& cmd : originalInstructions) {
				instructions.push_back(cmd->clone());
			}
		}
	}
}

bool ForCommand::hasFinished() const {
	return currentRepeat == repeatCount;
}

std::unique_ptr<Command> ForCommand::clone() const {
	std::vector<std::unique_ptr<Command>> copiedInstructions;

	for (const auto& cmd : originalInstructions) {
		copiedInstructions.push_back(cmd->clone());
	}

	return std::make_unique<ForCommand>(owner, move(copiedInstructions), repeatCount);
}



ReadCommand::ReadCommand(Process* owner, const std::string var, uint32_t memoryAddress) : Command(owner, READ), var(var), memoryAddress(memoryAddress) {}

void ReadCommand::execute(int depth) {
	uint16_t value = owner->getVariable(memoryAddress);

	if (!owner->hasViolated()) {
		owner->setVariable(var, value);

		std::stringstream logMessage;
		logMessage << std::string(depth * 2, ' ') << "Executing READ command: value " << value << " found on memory address 0x" << std::uppercase << std::hex << memoryAddress << " set to " << var;
		owner->appendLog(logMessage.str());
	}
}

std::unique_ptr<Command> ReadCommand::clone() const {
	return std::make_unique<ReadCommand>(*this);
}



WriteCommand::WriteCommand(Process* owner, uint32_t memoryAddress, std::string value) : Command(owner, WRITE), memoryAddress(memoryAddress), value(value) {}

void WriteCommand::execute(int depth) {
	bool isVariable = (value.rfind("var", 0) == 0);
	uint16_t val = isVariable ? owner->getVariable(value) : static_cast<uint16_t>(stoul(value));
	owner->setVariable(memoryAddress, val);

	if (!owner->hasViolated()) {
		std::stringstream logMessage;
		logMessage << std::string(depth * 2, ' ') << "Executing WRITE command: memory address 0x" << std::uppercase << std::hex << memoryAddress << " with value " << std::to_string(val);
		if (isVariable) {
			logMessage << " from variable '" << value << "'";
		}
		owner->appendLog(logMessage.str());
	}
}

std::unique_ptr<Command> WriteCommand::clone() const {
	return std::make_unique<WriteCommand>(*this);
}