#include "MemoryAllocator.h"

MemoryAllocator::MemoryAllocator(std::uint32_t maxOverallMem, std::uint32_t memPerFrame, std::atomic<std::uint64_t>& cpuCycles, std::unordered_map<int, std::shared_ptr<Process>>& processes) : maxOverallMem(maxOverallMem), memPerFrame(memPerFrame), numFrames(maxOverallMem / memPerFrame), cpuCycles(cpuCycles), processes(processes), numPagedIn(0), numPagedOut(0) {
	std::ofstream clearFile(backingStoreFile, std::ios::trunc);
	clearFile.close();
	for (std::uint32_t i = 0; i < numFrames; ++i) {
		frames.emplace_back(memPerFrame);
	}
	for (std::uint32_t i = 0; i < numFrames; ++i) {
		freeFrameList.push(i);
	}
}

std::uint32_t MemoryAllocator::getMaxOverallMem() const {
	return maxOverallMem;
}

std::uint32_t MemoryAllocator::getMemPerFrame() const {
	return memPerFrame;
}

std::vector<Frame> MemoryAllocator::getFrames() const {
	return frames;
}

std::vector<Frame> MemoryAllocator::getFramesState() const {
	return framesState;
}

int MemoryAllocator::getNumPagedIn() const {
	return numPagedIn;
}

int MemoryAllocator::getNumPagedOut() const {
	return numPagedOut;
}

int MemoryAllocator::allocate(Process* process, int pageIndex) {
	int frameIndex;
	if (process->isPageInMemory(pageIndex)) {
		frameIndex = process->getFrameIndexForPage(pageIndex);
		frames[frameIndex].lastAccessCycle = cpuCycles.load();
	}
	else {
		frameIndex = findFreeOrEvictFrame();
		Frame& frame = frames[frameIndex];

		if (frame.processID != -1) {
			writePageToBackingStore(frame.processID, frame.pageIndex, frame.data);
			auto it = processes.find(frame.processID);
			if (it != processes.end()) {
				it->second->evictPage(frame.pageIndex);
			}
			numPagedOut++;
		}

		if (process->wasPageEvicted(pageIndex)) {
			frame.data = readPageFromBackingStore(process->getProcessID(), pageIndex);
			numPagedIn++;
		}
		else {
			frame.data.assign(memPerFrame / 2, std::nullopt);
		}

		frame.processID = process->getProcessID();
		frame.pageIndex = pageIndex;
		frame.lastAccessCycle = cpuCycles.load();

		process->updatePageTable(pageIndex, frameIndex);
	}

	return frameIndex;
}

int MemoryAllocator::findFreeOrEvictFrame() {
	int index;
	if (!freeFrameList.empty()) {
		index = freeFrameList.front();
		freeFrameList.pop();
	}
	else {
		auto evictIt = std::min_element(frames.begin(), frames.end(), [](const Frame& a, const Frame& b) { return a.lastAccessCycle < b.lastAccessCycle; });
		index = static_cast<int>(std::distance(frames.begin(), evictIt));
	}
	return index;
}

std::vector<std::optional<std::uint16_t>>& MemoryAllocator::accessFrameData(int frameIndex) {
	return frames[frameIndex].data;
}

std::vector<std::optional<std::uint16_t>> MemoryAllocator::readPageFromBackingStore(int pid, int pageIndex) const {
	std::ifstream in(backingStoreFile);
	std::string header = std::to_string(pid) + " " + std::to_string(pageIndex) + ":";
	std::string line;

	while (getline(in, line)) {
		if (line.starts_with(header)) {
			std::vector<std::optional<std::uint16_t>> result;
			std::istringstream iss(line.substr(header.length()));
			std::string token;
			while (iss >> token) {
				if (token == "-1") result.push_back(std::nullopt);
				else result.push_back(static_cast<std::uint16_t>(stoi(token)));
			}
			return result;
		}
	}
	return {};	
}

void MemoryAllocator::deallocate(int pid) {
	for (int i = 0; i < frames.size(); ++i) {
		auto& frame = frames[i];
		if (frame.processID == pid) {
			frame.processID = -1;
			frame.pageIndex = 0;
			frame.lastAccessCycle = 0;
			std::fill(frame.data.begin(), frame.data.end(), std::nullopt);
			freeFrameList.push(i);
		}
	}

	std::ifstream in(backingStoreFile);
	std::ofstream temp("temp_store.txt");
	std::string line;

	while (std::getline(in, line)) {
		if (!line.starts_with(std::to_string(pid) + " ")) {
			temp << line << "\n";
		}
	}

	in.close();
	temp.close();

	std::filesystem::rename("temp_store.txt", backingStoreFile);
}

void MemoryAllocator::writePageToBackingStore(int pid, int pageIndex, const std::vector<std::optional<std::uint16_t>>& data) const {
	std::ifstream in(backingStoreFile);
	std::ofstream temp("temp_store.txt");

	std::string header = std::to_string(pid) + " " + std::to_string(pageIndex) + ":";

	std::string line;
	while (std::getline(in, line)) {
		if (!line.starts_with(header)) {
			temp << line << "\n";
		}
	}

	temp << pid << " " << pageIndex << ":";
	for (auto& opt : data) {
		temp << " " << (opt.has_value() ? std::to_string(opt.value()) : "-1");
	}
	temp << "\n";

	in.close();
	temp.close();
	std::filesystem::rename("temp_store.txt", backingStoreFile);
}

void MemoryAllocator::setFramesState(std::vector<Frame> frames) {
	framesState = frames;
}