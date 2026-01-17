#include <atomic>
#include <memory>
#include <mutex>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <stdexcept>

#include "utils.h"
#include "Process.h"
#include "MemoryAllocator.h"
#include "Scheduler.h"

int main() {
	std::atomic<int> id = 1;
	std::atomic<uint64_t> cpuCycles = 0;

	std::uint8_t numCPU;
	std::uint64_t quantumCycles, batchProcessFreq, minIns, maxIns, delayPerExec;
	std::uint32_t maxOverallMem, memPerFrame, minMemPerProc, maxMemPerProc;

	std::string schedulerType;

	std::unordered_map<int, std::shared_ptr<Process>> processes;
	std::vector<ProcessState> processesState;
	std::mutex processesMutex, memoryMutex;

	std::thread schedulerThread;

	std::unique_ptr<Scheduler> scheduler;
	std::unique_ptr<MemoryAllocator> memoryAllocator;

	bool isInitialized = false;



	printHeader();
	while (true) {
		std::string command;
		std::cout << "Enter a command: ";
		std::getline(std::cin, command);

		std::istringstream iss(command);
		std::vector<std::string> words;
		std::string word;

		while (iss >> word) {
			words.push_back(word);
		}

		if (!isInitialized) {
			if (command == "initialize") {
				std::cout << command << " command recognized. Successfully initialized." << std::endl;
				isInitialized = true;
				std::ifstream inputFile("config.txt");
				if (!inputFile) {
					std::cerr << "Error opening file!" << std::endl;
					return 1;
				}
				std::string line;
				while (std::getline(inputFile, line)) {
					std::istringstream iss(line);
					std::string key;
					iss >> key;

					if (key == "num-cpu") {
						int temp;
						iss >> temp;
						numCPU = static_cast<uint8_t>(temp);
					}
					else if (key == "scheduler") {
						std::getline(iss, schedulerType, '"');
						std::getline(iss, schedulerType, '"');
					}
					else if (key == "quantum-cycles") {
						iss >> quantumCycles;
					}
					else if (key == "batch-process-freq") {
						iss >> batchProcessFreq;
					}
					else if (key == "min-ins") {
						iss >> minIns;
					}
					else if (key == "max-ins") {
						iss >> maxIns;
					}
					else if (key == "delay-per-exec") {
						iss >> delayPerExec;
					}
					else if (key == "max-overall-mem") {
						iss >> maxOverallMem;
					}
					else if (key == "mem-per-frame") {
						iss >> memPerFrame;
					}
					else if (key == "min-mem-per-proc") {
						iss >> minMemPerProc;
					}
					else if (key == "max-mem-per-proc") {
						iss >> maxMemPerProc;
					}
				}
				inputFile.close();
				memoryAllocator = std::make_unique<MemoryAllocator>(maxOverallMem, memPerFrame, cpuCycles, processes);
				scheduler = std::make_unique<Scheduler>(numCPU, schedulerType, quantumCycles, batchProcessFreq, minIns, maxIns, delayPerExec, cpuCycles, processes, id, processesMutex, processesState, minMemPerProc, maxMemPerProc, *memoryAllocator, memoryMutex);
			}
			else if (command == "exit") {
				break;
			}
			else {
				std::cerr << command << " command unrecognized. Input 'initialize' to isInitialized or 'exit' to end." << std::endl;
			}
		}
		else {
			if (command.empty()) {
				std::cerr << " command not recognized. Not doing anything." << std::endl;
			}
			else if (words[0] == "screen") {
				if (words.size() == 2 && words[1] == "-ls") {
					std::lock_guard<std::mutex> lock(processesMutex);
					int runningCoreCount = 0;
					for (const auto& processState : processesState) {
						if (processState.currentCore != -1) {
							runningCoreCount++;
						}
					}
					std::cout << std::endl;
					std::cout << "CPU Utilization: " << (static_cast<float>(runningCoreCount) / numCPU) * 100 << "%" << std::endl;
					std::cout << "Cores Used: " << runningCoreCount << std::endl;
					std::cout << "Cores Available: " << numCPU - runningCoreCount << std::endl;
					std::cout << "----------------------------------------------" << std::endl;
					std::cout << "Running processes: " << std::endl;
					for (const auto& processState : processesState) {
						if (!processState.finished) {
							if (processState.currentCore != -1) {
								std::cout << processState.processName << " " << processState.createdAt << " " << "Core: " << processState.currentCore << " " << processState.totalInstructions - processState.remainingInstructions << " / " << processState.totalInstructions << std::endl;
							}
							else {
								std::cout << processState.processName << " " << processState.createdAt << " " << "Core: N/A " << processState.totalInstructions - processState.remainingInstructions << " / " << processState.totalInstructions << std::endl;
							}
						}
					}
					std::cout << "\nFinished processes: " << std::endl;
					for (const auto& processState : processesState) {
						if (processState.finished) {
							std::cout << processState.processName << " " << processState.createdAt << " " << "Finished " << processState.totalInstructions - processState.remainingInstructions << " / " << processState.totalInstructions << std::endl;
						}
					}
					std::cout << "----------------------------------------------" << std::endl << std::endl;
				}
				else if (words.size() == 3 && words[1] == "-r") {
					std::string targetName = words[2];
					bool found = false;
					for (const auto& [processId, proc] : processes) {
						if (proc->getProcessName() == targetName) {
							if(proc->hasViolated()){
								std::cout << proc->getViolationLog() << std::endl;
							} else if (!proc->hasFinished()) {
								proc->getCommandConsole();
							}
							found = true;
							break;
						}
					}
					if (!found) {
						std::cout << "Process " << targetName << " not found." << std::endl;
					}
				}
				else if (words.size() == 4 && words[1] == "-s") {
					std::uint32_t processMemorySize = static_cast<uint32_t>(std::stoul(words[3]));
					if (processMemorySize < 64 || processMemorySize > 65536 || (processMemorySize & (processMemorySize - 1)) != 0) {
						std::cerr << "Invalid memory allocation. The memory size must be between 64 and 65536. Not doing anything." << std::endl;
					} else {
						auto proc = make_shared<Process>(words[2], minIns, maxIns, id, processMemorySize, memoryAllocator.get());
						id.fetch_add(1);
						processes[proc->getProcessID()] = proc;
						scheduler->addProcess(proc);
						proc->getCommandConsole();
					}
				}
				else if (words.size() > 4 && words[1] == "-c") {
					std::uint32_t processMemorySize = static_cast<uint32_t>(std::stoul(words[3]));
					if (processMemorySize < 64 || processMemorySize > 65536 || (processMemorySize & (processMemorySize - 1)) != 0) {
						std::cerr << "“Invalid memory allocation. The memory size must be between 64 and 65536. Not doing anything." << std::endl;
					}
					else {
						std::vector<std::string> instructions = getInstructions(std::vector<std::string>(words.begin() + 4, words.end()));
						if (instructions.empty()) {
							std::cerr << "Invalid command. Number of instructions exceeded 50. Not doing anything." << std::endl;
						}
						else {
							int numInstructions = std::stoi(instructions[instructions.size() - 1]);
							auto proc = make_shared<Process>(words[2], numInstructions, numInstructions, id, processMemorySize, memoryAllocator.get(), false);
							std::vector<std::unique_ptr<Command>> instructionList;
							generateInstructions(proc.get(), instructions, instructionList, 0);
							proc->setInstructions(std::move(instructionList));
							id.fetch_add(1);
							processes[proc->getProcessID()] = proc;
							scheduler->addProcess(proc);
							proc->getCommandConsole();
						}
					}
				}
				else {
					std::cerr << command << " command not recognized. Not doing anything." << std::endl;
				}
			}
			else if (command == "scheduler-start") {
				std::cout << command << " command recognized. Doing something." << std::endl;
				scheduler->startGenerating();
			}
			else if (command == "scheduler-stop") {
				std::cout << command << " command recognized. Doing something." << std::endl;
				scheduler->stopGenerating();
			}
			else if (command == "report-util") {
				std::ofstream outFile("csopesy-log.txt");
				if (!outFile) {
					std::cerr << "Failed to open file for writing!" << std::endl;
				}
				else {
					std::lock_guard<std::mutex> lock(processesMutex);
					int runningCoreCount = 0;
					for (const auto& processState : processesState) {
						if (processState.currentCore != -1) {
							runningCoreCount++;
						}
					}
					outFile << "CPU Utilization: " << (static_cast<float>(runningCoreCount) / numCPU) * 100 << "%" << std::endl;
					outFile << "Cores Used: " << runningCoreCount << std::endl;
					outFile << "Cores Available: " << numCPU - runningCoreCount << std::endl;
					outFile << "----------------------------------------------" << std::endl;
					outFile << "Running processes: " << std::endl;
					for (const auto& processState : processesState) {
						if (!processState.finished) {
							if (processState.currentCore != -1) {
								outFile << processState.processName << " " << processState.createdAt << " " << "Core: " << processState.currentCore << " " << processState.totalInstructions - processState.remainingInstructions << " / " << processState.totalInstructions << std::endl;
							}
							else {
								outFile << processState.processName << " " << processState.createdAt << " " << "Core: N/A " << processState.totalInstructions - processState.remainingInstructions << " / " << processState.totalInstructions << std::endl;
							}
						}
					}
					outFile << "\nFinished processes: " << std::endl;
					for (const auto& processState : processesState) {
						if (processState.finished) {
							outFile << processState.processName << " " << processState.createdAt << " " << "Finished " << processState.totalInstructions - processState.remainingInstructions << " / " << processState.totalInstructions << std::endl;
						}
					}
					outFile << "----------------------------------------------" << std::endl;
					std::cout << "Report generated at csopesy-log.txt" << std::endl;
					outFile.close();
				}
			}
			else if (command == "clear") {
				std::cout << command << " command recognized. Doing something." << std::endl;
				system("cls");
				printHeader();
			}
			else if (command == "process-smi") {
				std::cout << std::endl;
				std::cout << "----------------------------------------------" << std::endl;
				std::cout << " | PROCESS-SMI V01.00 Driver Version: 01.00 | " << std::endl;
				std::cout << "----------------------------------------------" << std::endl;
				std::lock_guard<std::mutex> processLock(processesMutex);
				std::lock_guard<std::mutex> memoryLock(memoryMutex);
				int runningCoreCount = 0;
				for (const auto& processState : processesState) {
					if (processState.currentCore != -1) {
						runningCoreCount++;
					}
				}
				std::cout << "CPU-Util: " << (static_cast<float>(runningCoreCount) / numCPU) * 100 << "%" << std::endl;
				std::vector<Frame> frames = memoryAllocator->getFramesState();
				std::uint32_t usedMemory = 0;
				for (int i = 0; i < frames.size(); i++) {
					if (frames[i].processID != -1) {
						usedMemory += memoryAllocator->getMemPerFrame();
					}
				}
				std::uint32_t totalMemory = memoryAllocator->getMaxOverallMem();
				std::cout << "Memory Usage: " << usedMemory << " / " << totalMemory << std::endl;
				std::cout << "Memory Util: " << (static_cast<float>(usedMemory) / totalMemory) * 100 << "%" << std::endl;
				std::cout << std::endl;
				std::cout << "==============================================" << std::endl;
				std::cout << "Running processes and memory usage:" << std::endl;
				std::cout << "----------------------------------------------" << std::endl;
				std::unordered_map<int, int> processMemoryMap;
				for (int i = 0; i < frames.size(); i++) {
					if (frames[i].processID != -1) {
						processMemoryMap[frames[i].processID] += memoryAllocator->getMemPerFrame();
					}
				}
				for (const auto& entry : processMemoryMap) {
					int processIdToIndex = entry.first - 1;
					int memory = entry.second;
					if (!processesState[processIdToIndex].finished && processesState[processIdToIndex].currentCore != -1) {
						std::cout << processesState[processIdToIndex].processName << " " << memory << "B" << std::endl;
					}
				}
				std::cout << "----------------------------------------------" << std::endl << std::endl;
			}
			else if (command == "vmstat") {
				std::cout << std::endl << "Total memory: " << memoryAllocator->getMaxOverallMem() << std::endl;
				std::vector<Frame> frames = memoryAllocator->getFramesState();
				std::uint32_t usedMemory = 0;
				for (int i = 0; i < frames.size(); i++) {
					if (frames[i].processID != -1) {
						usedMemory += memoryAllocator->getMemPerFrame();
					}
				}
				std::cout << "Used Memory: " << usedMemory << std::endl;
				std::cout << "Free Memory: " << memoryAllocator->getMaxOverallMem() - usedMemory << std::endl;
				std::cout << "Idle CPU Ticks: " << scheduler->getIdleCycles() << std::endl;
				std::cout << "Active CPU Ticks: " << scheduler->getActiveCycles() << std::endl;
				std::cout << "Total CPU Ticks: " << cpuCycles << std::endl;
				std::cout << "Num Paged In: " << memoryAllocator->getNumPagedIn() << std::endl;
				std::cout << "Num Paged out: " << memoryAllocator->getNumPagedOut() << std::endl << std::endl;
			}
			else if (command == "exit") {
				break;
			}
			else {
				std::cerr << command << " command not recognized. Not doing anything." << std::endl;
			}
		}
	}
}
