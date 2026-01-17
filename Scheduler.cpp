#include "Scheduler.h"
#include "MemoryAllocator.h"

Scheduler::Scheduler(uint8_t cores, const std::string& type, std::uint64_t quantumCycles, std::uint64_t batchProcessFreq, std::uint64_t minIns, std::uint64_t maxIns, std::uint64_t delayPerExec, std::atomic<std::uint64_t>& cycles, std::unordered_map<int, std::shared_ptr<Process>>& processes, std::atomic<int>& id, std::mutex& processesMutex, std::vector<ProcessState>& processesState, std::uint32_t minMemPerProc, std::uint32_t maxMemPerProc, MemoryAllocator& memoryAllocator, std::mutex& memoryMutex) :
	cores(cores), coreProcesses(cores), type(type), quantumCycles(quantumCycles), batchProcessFreq(batchProcessFreq), minIns(minIns), maxIns(maxIns), delayPerExec(delayPerExec), cpuCycles(cycles), processes(processes), id(id), processesMutex(processesMutex), processesState(processesState), minMemPerProc(minMemPerProc), maxMemPerProc(maxMemPerProc), memoryAllocator(memoryAllocator), memoryMutex(memoryMutex) {

	for (int i = 0; i < cores; ++i) {
		coreThreads.emplace_back(&Scheduler::coreLoop, this, i);
		coreThreads.back().detach();
		listDelayPerExec.push_back(delayPerExec);
	}

	{
		std::unique_lock<std::mutex> lk(coreStartupMutex);
		coreStartupCV.wait(lk, [&]() { return num_cpuReady == cores; });
	}

	schedulerThread = std::thread(&Scheduler::run, this);
	schedulerThread.detach();
}

void Scheduler::run() {
	while (true) {
		while (run_cpu.load()) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}

		{
			std::lock_guard<std::mutex> lock(memoryMutex);
			memoryAllocator.setFramesState(memoryAllocator.getFrames());
		}

		runScheduler();

		if (isGenerating) {
			if (generationStartCycle == -1) {
				generationStartCycle = cpuCycles;
			}
			if ((cpuCycles - generationStartCycle) % batchProcessFreq == 0) {
				std::string pad = id < 10 ? "0" : "";
				std::string name = "p" + pad + std::to_string(id);
				uint32_t mem_per_proc = getRandomPowerOf2(minMemPerProc, maxMemPerProc);
				auto p = make_shared<Process>(name, minIns, maxIns, id, mem_per_proc, &memoryAllocator);
				processes[p->getProcessID()] = p;
				addProcess(p);
				id.fetch_add(1);
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
		}

		if (anyCoreActive) {
			activeCycles.fetch_add(1);
		}
		else {
			idleCycles.fetch_add(1);
		}
		cpuCycles.fetch_add(1);
	}
}

void Scheduler::runScheduler() {
	std::lock_guard<std::mutex> lock(coreAssignmentMutex);

	anyCoreActive = false;
	for (int i = 0; i < cores; ++i) {
		if (!coreProcesses[i].has_value() && !readyQueue.empty()) {
			std::shared_ptr<Process> proc = readyQueue.front();
			readyQueue.pop();
			coreProcesses[i] = proc;
			proc->setCurrentCore(i);
			if (type == "rr") {
				quantumRemaining[proc->getProcessName()] = quantumCycles;
			}
		}
		if (coreProcesses[i].has_value()) {
			anyCoreActive = true;
		}
	}

	{
		std::lock_guard<std::mutex> lock(processesMutex);
		processesState.clear();
		for (const auto& process : processes) {
			processesState.push_back(ProcessState(process.second));
		}
	}

	run_cpu.store(true);
	coreAssignmentCV.notify_all();
}

void Scheduler::coreLoop(int coreId) {
	std::this_thread::sleep_for(std::chrono::milliseconds(coreId * 2));

	{
		std::lock_guard<std::mutex> lk(coreStartupMutex);
		if (num_cpuReady < cores)
			num_cpuReady++;
		if (num_cpuReady == cores)
			coreStartupCV.notify_one();
	}

	while (true) {
		std::shared_ptr<Process> proc;

		std::unique_lock<std::mutex> lock(coreAssignmentMutex);
		coreAssignmentCV.wait(lock, [&]() {
			return run_cpu.load() && coreId == currentCoreToExecute.load();
		});

		if (coreProcesses[coreId].has_value()) {
			proc = coreProcesses[coreId].value();
			lock.unlock();

			const std::string pname = proc->getProcessName();

			if (listDelayPerExec[coreId] == 0) {
				proc->executeInstruction();
				if (type == "rr") {
					quantumRemaining[pname]--;
				}
				listDelayPerExec[coreId] = delayPerExec;
			}
			else {
				listDelayPerExec[coreId]--;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(1));

			lock.lock();
			if (proc->hasFinished()) {
				memoryAllocator.deallocate(proc->getProcessID());
				proc->setCurrentCore(-1);
				coreProcesses[coreId].reset();
				if (type == "rr") {
					quantumRemaining.erase(pname);
				}
			}
			else if (type == "rr" && quantumRemaining[pname] == 0) {
				proc->setCurrentCore(-1);
				coreProcesses[coreId].reset();
				readyQueue.push(proc);
				quantumRemaining.erase(pname);
			}
		}

		if (currentCoreToExecute.load() == cores - 1) {
			run_cpu.store(false);
			currentCoreToExecute.store(0);
		}
		else {
			currentCoreToExecute++;
		}

		coreAssignmentCV.notify_all();
	}
}

void Scheduler::startGenerating() {
	isGenerating = true;
}

void Scheduler::stopGenerating() {
	isGenerating = false;
	generationStartCycle = -1;
}

void Scheduler::addProcess(const std::shared_ptr<Process>& process) {
	readyQueue.push(process);
}

uint64_t Scheduler::getIdleCycles() const {
	return idleCycles.load();
}

uint64_t Scheduler::getActiveCycles() const {
	return activeCycles.load();
}