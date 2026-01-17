#include "Process.h"
#include "utils.h"
Process::Process(const std::string& name, std::uint64_t minIns, std::uint64_t maxIns, int i, uint32_t memoryRequired, MemoryAllocator* allocator, bool isRandom) : processName(name), createdAt(getCurrentTimestamp()), processID(i), memoryRequired(memoryRequired), allocator(allocator) {
	pageTable.resize(memoryRequired / allocator->getMemPerFrame());
	logs << "Process name: " << processName << std::endl;
	logs << "ID: " << processID << std::endl;
	logs << "Logs:\n" << std::endl;

	if (isRandom) {
		std::uniform_int_distribution<std::uint64_t> insDist(minIns, maxIns);
		totalInstructions = insDist(gen);
		remainingInstructions = 0;

		generateInstructions(remainingInstructions, totalInstructions, instructionList);
	}
	else {
		totalInstructions = maxIns;
		remainingInstructions = minIns;
	}
}

void Process::generateInstructions(std::uint64_t& currentInstructions, std::uint64_t numInstructions, std::vector<std::unique_ptr<Command>>& loopInstructions, int depth) {
	while (currentInstructions < numInstructions) {
		int cmdType;
		std::uint64_t remainInstructions = numInstructions - currentInstructions;
		if (depth >= 2 || remainInstructions == 1) {
			cmdType = gen() % 7;
		}
		else {
			cmdType = gen() % 8;
		}

		std::unique_ptr<Command> cmd;
		switch (cmdType) {
			case 0: {
				std::string var = "var" + std::to_string(gen() % 32 + 1);
				std::uint16_t value = dist16(gen);
				cmd = std::make_unique<DeclareCommand>(this, var, value);
				currentInstructions++;
				break;
			}
			case 1: {
				std::string var1 = "var" + std::to_string(gen() % 32 + 1);
				std::string var2 = (gen() % 2 == 0) ? "var" + std::to_string(gen() % 8 + 1) : std::to_string(dist16(gen));
				std::string var3 = (gen() % 2 == 0) ? "var" + std::to_string(gen() % 8 + 1) : std::to_string(dist16(gen));
				cmd = std::make_unique<AddCommand>(this, var1, var2, var3);
				currentInstructions++;
				break;
			}
			case 2: {
				std::string var1 = "var" + std::to_string(gen() % 32 + 1);
				std::string var2 = (gen() % 2 == 0) ? "var" + std::to_string(gen() % 8 + 1) : std::to_string(dist16(gen));
				std::string var3 = (gen() % 2 == 0) ? "var" + std::to_string(gen() % 8 + 1) : std::to_string(dist16(gen));
				cmd = std::make_unique<SubtractCommand>(this, var1, var2, var3);
				currentInstructions++;
				break;
			}
			case 3: {
				std::string var = "var" + std::to_string(gen() % 32 + 1);
				std::string msg = "\"Result: \" + " + var;
				// std::string msg = "Hello world from " + processName + "!";
				cmd = std::make_unique<PrintCommand>(this, msg);
				currentInstructions++;
				break;
			}
			case 4: {
				uint8_t ticks = 1;
				cmd = std::make_unique<SleepCommand>(this, ticks);
				currentInstructions++;
				break;
			}
			case 5: {
				std::string var = "var" + std::to_string(gen() % 32 + 1);
				uint32_t memoryaddress = (gen() % (memoryRequired / 2)) * 2;
				cmd = std::make_unique<ReadCommand>(this, var, memoryaddress);
				currentInstructions++;
				break;
			}
			case 6: {
				uint32_t memoryaddress = (gen() % (memoryRequired / 2)) * 2;
				std::string value = "var" + std::to_string(gen() % 32 + 1);
				cmd = std::make_unique<WriteCommand>(this, memoryaddress, value);
				currentInstructions++;
				break;
			}
			case 7: {
				std::uint64_t numInstructionsLoop = gen() % (remainInstructions - 1) + 2;
				std::vector<std::uint64_t> divisors = getDivisors(numInstructionsLoop);
				std::uint64_t numRepeats = divisors[gen() % divisors.size()];
				std::uint64_t instructions = 0;
				std::uint64_t instructionsInLoop = numInstructionsLoop / numRepeats;
				std::vector<std::unique_ptr<Command>> loopInstructionsForThisLoop;
				generateInstructions(instructions, instructionsInLoop, loopInstructionsForThisLoop, depth + 1);
				cmd = std::make_unique<ForCommand>(this, move(loopInstructionsForThisLoop), numRepeats);
				currentInstructions += numInstructionsLoop;
				break;
			}
		}
		loopInstructions.push_back(std::move(cmd));
	}
}

std::string Process::getProcessName() const {
	return processName;
}

std::string Process::getCreatedAt() const {
	return createdAt;
}

std::string Process::getViolationLog() const {
	return violationLog;
}

int Process::getProcessID() const {
	return processID;
}

int Process::getCurrentCore() const {
	return currentCore;
}

int Process::getFrameIndexForPage(int pageIndex) const {
	return pageTable[pageIndex].frameIndex;
}

std::uint64_t Process::getTotalInstructions() const {
	return totalInstructions;
}

std::uint64_t Process::getRemainingInstructions() const {
	return remainingInstructions;
}

bool Process::isValidAddress(std::uint32_t address) {
	if (address >= memoryRequired || address % 2 != 0) {
		handleViolation(address);
		return false;
	}
	return true;
}

std::uint16_t Process::getVariable(const std::string& name) {
	if (symbolTable.find(name) == symbolTable.end()) {
		std::uint32_t addr = static_cast<std::uint32_t>(symbolTable.size()) * 2;
		symbolTable[name] = addr;
	}

	std::uint32_t address = symbolTable[name];
	int page = address / allocator->getMemPerFrame();
	int offset = address % allocator->getMemPerFrame();;

	int frameIdx = allocator->allocate(this, page);
	auto& data = allocator->accessFrameData(frameIdx);
	offset /= 2;
	if (!data[offset].has_value()) {
		data[offset] = 0;
	}

	return data[offset].value();
}

std::uint16_t Process::getVariable(std::uint32_t address) {
	if (isValidAddress(address)) {
		int page = address / allocator->getMemPerFrame();
		int offset = address % allocator->getMemPerFrame();;

		int frameIdx = allocator->allocate(this, page);
		auto& data = allocator->accessFrameData(frameIdx);
		offset /= 2;
		if (!data[offset].has_value()) {
			data[offset] = 0;
		}

		return data[offset].value();
	}
	else {
		return 0;
	}
}

std::uint32_t Process::getMemoryRequired() const {
	return memoryRequired;
}

bool Process::hasFinished() const {
	return remainingInstructions == 0 || violated;
}

bool Process::hasViolated() const {
	return violated;
}

bool Process::isPageInMemory(int pageIndex) const {
	return pageTable[pageIndex].inMemory;
}

bool Process::wasPageEvicted(int pageIndex) const {
	return pageTable[pageIndex].wasEvicted;
}

void Process::setCurrentCore(int coreID) {
	currentCore = coreID;
}

void Process::setVariable(const std::string& name, std::uint16_t value) {
	if (symbolTable.find(name) == symbolTable.end()) {
		std::uint32_t addr = static_cast<std::uint32_t>(symbolTable.size()) * 2;
		symbolTable[name] = addr;
	}

	std::uint32_t address = symbolTable[name];
	int page = address / allocator->getMemPerFrame();
	int offset = address % allocator->getMemPerFrame();;
	offset /= 2;
	int frameIdx = allocator->allocate(this, page);
	allocator->accessFrameData(frameIdx)[offset] = value;
}

void Process::setVariable(std::uint32_t address, std::uint16_t value) {
	if (isValidAddress(address)) {
		int page = address / allocator->getMemPerFrame();
		int offset = address % allocator->getMemPerFrame();;
		offset /= 2;
		int frameIdx = allocator->allocate(this, page);
		allocator->accessFrameData(frameIdx)[offset] = value;
	}
}

void Process::updatePageTable(int pageIndex, int frameIndex) {
	pageTable[pageIndex].inMemory = true;
	pageTable[pageIndex].frameIndex = frameIndex;
	pageTable[pageIndex].wasEvicted = false;
}

void Process::evictPage(int pageIndex) {
	pageTable[pageIndex].inMemory = false;
	pageTable[pageIndex].frameIndex = -1;
	pageTable[pageIndex].wasEvicted = true;
}

void Process::executeInstruction() {
	auto& command = instructionList[currentIndex];

	command->execute();

	remainingInstructions--;

	if (command->hasFinished()) {
		currentIndex++;
	}
}

void Process::appendLog(const std::string& logLine) {
	logs << logLine << "\n";
}

void Process::getCommandConsole() {
	system("cls");
	while (true) {
		std::string command_console;
		std::cout << "Enter a command: ";
		std::getline(std::cin, command_console);
		if (command_console == "exit") {
			system("cls");
			printHeader();
			break;
		}
		else if (command_console == "process-smi") {
			std::cout << logs.str();
			if (!hasViolated()) {
				if (hasFinished()) {
					std::cout << std::endl << "Finished!\n" << std::endl;
				}
				else {
					std::cout << std::endl << "Current instruction line: " << totalInstructions - remainingInstructions << std::endl;
					std::cout << "Lines of code: " << totalInstructions << std::endl << std::endl;
				}
			}
		}
		else {
			std::cerr << command_console << " command not recognized. Not doing anything." << std::endl;
		}
	}
}

void Process::handleViolation(std::uint32_t address) {
	violated = true;
	std::stringstream violationStream;
	violationStream << std::endl << "Process " << processName << " shut down due to memory access violation error that occurred at " << getViolatedTimestamp() << ". 0x" << std::uppercase << std::hex << address << " invalid" << std::endl;
	violationLog = violationStream.str();
	appendLog(violationLog);
}

void Process::setInstructions(std::vector<std::unique_ptr<Command>>&& instructions) {
	instructionList = std::move(instructions);
}

std::string Process::getCurrentTimestamp() {
	time_t now = time(nullptr);
	tm ltm;

	localtime_s(&ltm, &now);

	char buffer[30];
	strftime(buffer, sizeof(buffer), "(%m/%d/%Y  %I:%M:%S %p)", &ltm);

	return std::string(buffer);
}

std::string Process::getViolatedTimestamp() {
    time_t now = time(nullptr);
    tm ltm;
    localtime_s(&ltm, &now);

    char buffer[16];
    strftime(buffer, sizeof(buffer), "<%H:%M:%S>", &ltm);

    return std::string(buffer);
}