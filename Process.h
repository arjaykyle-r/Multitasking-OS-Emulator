#pragma once

#include <cstdint>
#include <ctime>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>

#include "utils.h"
#include "Command.h"
#include "MemoryAllocator.h"

class Command;
class MemoryAllocator;

struct PageTableEntry {
	bool inMemory = false, wasEvicted = false;
	int frameIndex = -1;
};

class Process {
private:
	int processID, currentCore = -1;
	std::uint64_t totalInstructions, remainingInstructions, currentIndex = 0;
	std::uint32_t memoryRequired;

	std::string processName, createdAt, violationLog;
	std::ostringstream logs;

	std::vector<std::unique_ptr<Command>> instructionList;
	std::vector<PageTableEntry> pageTable;
	std::unordered_map<std::string, std::uint32_t> symbolTable;

	MemoryAllocator* allocator;

	bool violated = false;

	std::string getCurrentTimestamp();
	std::string getViolatedTimestamp();

	bool isValidAddress(std::uint32_t address);

	void generateInstructions(std::uint64_t& currentInstructions, std::uint64_t numInstructions, std::vector<std::unique_ptr<Command>>& loopInstructions, int depth = 0);
	void handleViolation(std::uint32_t address);

public:
	Process(const std::string& name, std::uint64_t minIns, std::uint64_t maxIns, int i, uint32_t memoryRequired, MemoryAllocator* allocator, bool isRandom = true);

	std::string getProcessName() const;
	std::string getCreatedAt() const;
	std::string getViolationLog() const;

	int getProcessID() const;
	int getCurrentCore() const;
	int getFrameIndexForPage(int pageIndex) const;

	std::uint64_t getRemainingInstructions() const;
	std::uint64_t getTotalInstructions() const;

	std::uint16_t getVariable(const std::string& name);
	std::uint16_t getVariable(std::uint32_t address);
	std::uint32_t getMemoryRequired() const;

	bool hasFinished() const;
	bool hasViolated() const;
	bool isPageInMemory(int pageIndex) const;
	bool wasPageEvicted(int pageIndex) const;

	void setCurrentCore(int coreID);
	void setVariable(const std::string& name, std::uint16_t value);
	void setVariable(std::uint32_t address, std::uint16_t value);

	void executeInstruction();
	void appendLog(const std::string& logLine);
	void getCommandConsole();

	void updatePageTable(int pageIndex, int frameIndex);
	void evictPage(int pageIndex);

	void setInstructions(std::vector<std::unique_ptr<Command>>&& instructions);
};

struct ProcessState {
	std::string processName;
	std::string createdAt;
	int currentCore;
	std::uint64_t totalInstructions, remainingInstructions;
	bool finished;
	ProcessState(const std::shared_ptr<Process>& process) : processName(process->getProcessName()), createdAt(process->getCreatedAt()), currentCore(process->getCurrentCore()), totalInstructions(process->getTotalInstructions()), remainingInstructions(process->getRemainingInstructions()), finished(process->hasFinished()) {}
};