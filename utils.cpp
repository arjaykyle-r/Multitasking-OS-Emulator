#include "utils.h"

std::random_device rd;
std::mt19937_64 gen(rd());
std::uniform_int_distribution<std::uint16_t> dist16(0, UINT16_MAX);
std::uniform_int_distribution<std::uint32_t> dist32(0, UINT32_MAX);

void printHeader() {
	std::cout << R"( 
		   _____  _____   ____  _____  ______  ________     __
		  / ____|/ ____| / __ \|  __ \|  ____|/ ____|\ \   / /
		 | |    | (___  | |  | | |__) | |__  | (___   \ \_/ / 
		 | |     \___ \ | |  | |  ___/|  __|  \___ \   \   /  
		 | |____ ____) || |__| | |    | |____ ____) |   | |   
		  \_____|_____/  \____/|_|    |______|_____/    |_|  
														  )" << std::endl;
	std::cout << "\033[32mHello, Welcome to CSOPESY commandline!\033[0m" << std::endl;
	std::cout << "\033[33mType 'exit' to quit, 'clear' to clear the screen\033[0m" << std::endl;
}

std::vector<std::uint64_t> getDivisors(std::uint64_t num) {
	std::vector<std::uint64_t> divisors;

	for (std::uint64_t i = 2; i <= sqrt(num); i++) {
		if (num % i == 0) {
			divisors.push_back(i);
			if (i != num / i) {
				divisors.push_back(num / i);
			}
		}
	}

	if (num > 1) {
		divisors.push_back(num);
	}

	return divisors;
}

uint32_t getRandomPowerOf2(uint32_t min_mem_per_proc, uint32_t max_mem_per_proc) {
	uint32_t low = static_cast<uint32_t>(std::ceil(std::log2(min_mem_per_proc)));
	uint32_t high = static_cast<uint32_t>(std::floor(std::log2(max_mem_per_proc)));
	uint32_t random = dist32(gen) % (high - low + 1) + low;
	return static_cast<uint32_t>(1) << random;
}

std::vector<std::string> getInstructions(std::vector<std::string> words) {
	std::vector<std::string> instructions;
	std::string tempInstruction = "";
	words[0].erase(0, 1);
	int numInstructions = 0;
	for (int i = 0; i < words.size(); i++) {
		tempInstruction += words[i];
		if (tempInstruction.back() == ';' || i == words.size() - 1) {
			tempInstruction.erase(tempInstruction.size() - 1);
			instructions.push_back(tempInstruction);
			tempInstruction = "";
			if (!instructions.empty() && instructions[instructions.size() - 1].find("FOR") == 0) {
				numInstructions += countInstructionsInForLoop(instructions[instructions.size() - 1]);
			}
			else {
				numInstructions++;
			}
		}
		else {
			tempInstruction += " ";
		}
	}
	if (numInstructions > 50) {
		return {};
	}
	else {
		instructions.push_back(std::to_string(numInstructions));
		return instructions;
	}
}

int countInstructionsInForLoop(const std::string& forLoop) {
	if (forLoop.substr(0, 3) != "FOR" || forLoop.back() != ')') {
		throw std::invalid_argument("Invalid FOR loop format.");
	}
	std::string content = forLoop.substr(4, forLoop.size() - 5);
	std::stack<char> parenthesesStack;
	std::vector<int> instructionCounts;
	int instructionCount = 0;
	for (size_t i = 0; i < content.size(); ++i) {
		char currentChar = content[i];
		if (currentChar == '[') {
			parenthesesStack.push(currentChar);
			instructionCounts.push_back(0);
		}
		else if (currentChar == ']') {
			instructionCounts[parenthesesStack.size() - 1]++;
			size_t j = i + 3;
			std::string repeatStr = "";
			while (j < content.size() && std::isdigit(content[j])) {
				repeatStr += content[j];
				j++;
			}
			if (!repeatStr.empty()) {
				int repeats = std::stoi(repeatStr);
				int innerCount = instructionCounts[parenthesesStack.size() - 1] * repeats;
				instructionCounts[parenthesesStack.size() - 1] = 0;
				if (parenthesesStack.size() > 1) {
					instructionCounts[parenthesesStack.size() - 2] += innerCount;
				}
				else {
					instructionCount = innerCount;
				}
			}
			parenthesesStack.pop();
		}
		else if ((currentChar == ';' || currentChar == ',') && content[i - 1] != ']' && content[i - 1] != ')') {
			instructionCounts[parenthesesStack.size() - 1]++;
		}
	}
	return instructionCount;
}

void generateInstructions(Process* owner, std::vector<std::string> stringInstructions, std::vector<std::unique_ptr<Command>>& loopInstructions, int depth) {
	for (int i = 0; i < stringInstructions.size() - 1; i++) {
		std::unique_ptr<Command> cmd;
		std::string curInstruction = stringInstructions[i];
		std::istringstream iss(curInstruction);
		std::string instructionWord;
		std::vector<std::string> instructionWords;
		while (iss >> instructionWord) {
			instructionWords.push_back(instructionWord);
		}

		if (curInstruction.find("DECLARE") == 0) {
			std::string var = instructionWords[1];
			std::uint16_t value = static_cast<uint16_t>(std::stoul(instructionWords[2]));
			cmd = std::make_unique<DeclareCommand>(owner, var, value);
		}
		else if (curInstruction.find("ADD") == 0) {
			std::string var1 = instructionWords[1];
			std::string var2 = instructionWords[2];
			std::string var3 = instructionWords[3];
			cmd = std::make_unique<AddCommand>(owner, var1, var2, var3);
		}
		else if (curInstruction.find("SUBTRACT") == 0) {
			std::string var1 = instructionWords[1];
			std::string var2 = instructionWords[2];
			std::string var3 = instructionWords[3];
			cmd = std::make_unique<SubtractCommand>(owner, var1, var2, var3);
		}
		else if (curInstruction.find("PRINT") == 0) {
			std::string var = instructionWords[instructionWords.size() - 1].erase(instructionWords[instructionWords.size() - 1].size() - 1);
			std::string msg = instructionWords[0].substr(8) + " +" + var;
			cmd = std::make_unique<PrintCommand>(owner, msg);
		}
		else if (curInstruction.find("SLEEP") == 0) {
			uint8_t ticks = 1;
			cmd = std::make_unique<SleepCommand>(owner, ticks);
		}
		else if (curInstruction.find("READ") == 0) {
			std::string var = instructionWords[1];
			std::uint32_t memory_address = static_cast<uint32_t>(std::stoul(instructionWords[2], nullptr, 0));
			cmd = std::make_unique<ReadCommand>(owner, var, memory_address);
		}
		else if (curInstruction.find("WRITE") == 0) {
			std::uint32_t memory_address = static_cast<uint32_t>(std::stoul(instructionWords[1], nullptr, 0));
			std::string value = instructionWords[2];
			cmd = std::make_unique<WriteCommand>(owner, memory_address, value);
		}
		else if (curInstruction.find("FOR") == 0) {
			size_t firstBracket = curInstruction.find('[');
			size_t lastBracket = curInstruction.rfind(']');
			std::string forInstructions = curInstruction.substr(firstBracket, lastBracket - firstBracket + 1);

			std::string result;
			result.reserve(forInstructions.size());

			for (size_t i = 0; i < forInstructions.size(); ++i) {
				if (forInstructions[i] == ',' && (i == 0 || forInstructions[i - 1] != ']')) {
					result += ';';
				}
				else {
					result += forInstructions[i];
				}
			}

			std::vector<std::string> tokens;
			std::istringstream iss(result);
			std::string token;
			while (iss >> token) {
				tokens.push_back(token);
			}
			std::vector<std::string> tempInstructions = getInstructions(tokens);
			std::vector<std::unique_ptr<Command>> loopInstructionsForThisLoop;
			size_t comma = curInstruction.rfind(',');
			std::string tempNumRepeats = curInstruction.substr(comma + 2, curInstruction.size() - 1 - comma - 2);
			std::uint64_t numRepeats = std::stoull(tempNumRepeats);
			generateInstructions(owner, tempInstructions, loopInstructionsForThisLoop, depth + 1);

			cmd = std::make_unique<ForCommand>(owner, std::move(loopInstructionsForThisLoop), numRepeats);
		}

		loopInstructions.push_back(std::move(cmd));
	}
}