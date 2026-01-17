#pragma once

#include <iostream>
#include <memory>
#include <random>
#include <vector>
#include <stack>
#include <string>
#include "Command.h"
#include "Process.h"

class Command;
class Process;

extern std::random_device rd;
extern std::mt19937_64 gen;
extern std::uniform_int_distribution<std::uint16_t> dist16;

void printHeader();
std::vector<std::uint64_t> getDivisors(std::uint64_t num);
uint32_t getRandomPowerOf2(uint32_t min_mem_per_proc, uint32_t max_mem_per_proc);
std::vector<std::string> getInstructions(std::vector<std::string> words);
int countInstructionsInForLoop(const std::string& forLoop);
void generateInstructions(Process* owner, std::vector<std::string> stringInstructions, std::vector<std::unique_ptr<Command>>& loopInstructions, int depth);