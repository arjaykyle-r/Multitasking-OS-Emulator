#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <queue>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "Process.h"

class Process;

struct Frame {
	int processID = -1, pageIndex = -1;
	std::uint64_t lastAccessCycle = UINT64_MAX;
	std::vector<std::optional<uint16_t>> data;

	Frame(std::uint32_t memPerFrame) {
		data.resize(memPerFrame / 2, std::nullopt);
	}
};

class MemoryAllocator {
private:
	std::uint32_t maxOverallMem, memPerFrame, numFrames;
	int numPagedIn, numPagedOut;
	std::vector<Frame> frames, framesState;
	std::queue<int> freeFrameList;
	std::string backingStoreFile = "csopesy-backingstore.txt";

	std::atomic<std::uint64_t>& cpuCycles;
	std::unordered_map<int, std::shared_ptr<Process>>& processes;

	int findFreeOrEvictFrame();
	void writePageToBackingStore(int pid, int pageIndex, const std::vector<std::optional<std::uint16_t>>& data) const;
	std::vector<std::optional<std::uint16_t>> readPageFromBackingStore(int pid, int pageIndex) const;
public:
	MemoryAllocator(std::uint32_t maxOverallMem, std::uint32_t memPerFrame, std::atomic<std::uint64_t>& cpuCycles, std::unordered_map<int, std::shared_ptr<Process>>& processes);

	std::uint32_t getMaxOverallMem() const;

	std::uint32_t getMemPerFrame() const;

	std::vector<Frame> getFrames() const;

	std::vector<Frame> getFramesState() const;

	int getNumPagedIn() const;

	int getNumPagedOut() const;

	int allocate(Process* process, int pageIndex);

	void deallocate(int pid);

	void setFramesState(std::vector<Frame> frames);

	std::vector<std::optional<std::uint16_t>>& accessFrameData(int frameIndex);
};