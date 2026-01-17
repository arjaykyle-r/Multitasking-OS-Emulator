#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <ctime>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "Process.h"
#include "MemoryAllocator.h"

class Scheduler {
private:
	std::uint8_t cores;
	std::uint64_t quantumCycles, batchProcessFreq, minIns, maxIns, delayPerExec;
	std::uint64_t generationStartCycle = -1;
	std::uint32_t minMemPerProc, maxMemPerProc;
	std::vector<std::uint64_t> listDelayPerExec;

	bool isGenerating = false, anyCoreActive = false;

	std::atomic<bool> run_cpu{ false };
	std::atomic<int>& id;
	std::atomic<int> num_cpuReady = 0;
	std::atomic<int> currentCoreToExecute{ 0 };
	std::atomic<std::uint64_t>& cpuCycles;
	std::atomic<std::uint64_t> idleCycles, activeCycles;

	std::string type;

	std::thread schedulerThread;
	std::vector<std::thread> coreThreads;

	std::unordered_map<int, std::shared_ptr<Process>>& processes;
	std::unordered_map<std::string, std::uint64_t> quantumRemaining;
	std::vector<std::optional<std::shared_ptr<Process>>> coreProcesses;
	std::vector<ProcessState>& processesState;
	std::queue<std::shared_ptr<Process>> readyQueue;

	std::condition_variable coreStartupCV, coreAssignmentCV;

	std::mutex coreStartupMutex, coreAssignmentMutex;
	std::mutex& processesMutex;
	std::mutex& memoryMutex;

	MemoryAllocator& memoryAllocator;

	void run();
	void runScheduler();
	void coreLoop(int coreId);

public:
	Scheduler(uint8_t cores, const std::string& type, std::uint64_t quantumCycles, std::uint64_t batchProcessFreq, std::uint64_t minIns, std::uint64_t maxIns, std::uint64_t delayPerExec, std::atomic<std::uint64_t>& cycles, std::unordered_map<int, std::shared_ptr<Process>>& processes, std::atomic<int>& id, std::mutex& processesMutex, std::vector<ProcessState>& processesState, std::uint32_t minMemPerProc, std::uint32_t maxMemPerProc, MemoryAllocator& memoryAllocator, std::mutex& memoryMutex);

	void startGenerating();

	void stopGenerating();

	void addProcess(const std::shared_ptr<Process>& process);

	std::uint64_t getIdleCycles() const;

	std::uint64_t getActiveCycles() const;
};