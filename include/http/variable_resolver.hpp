#pragma once

#include "models/environment.hpp"
#include <random>
#include <regex>
#include <string>

class VariableResolver {
public:
    // Resolve all variables in text: {{varName}}, {{$uuid}}, {{$timestamp}}, etc.
    static std::string resolve(const std::string& text, const Environment* env,
                               const GlobalVariables* globals = nullptr);

    // Resolve built-in dynamic variables
    static std::string resolveBuiltIn(const std::string& varName);

    // Check if string contains variables
    static bool containsVariables(const std::string& text);

    // Extract all variable names from text
    static std::vector<std::string> extractVariableNames(const std::string& text);

    // Generate UUID
    static std::string generateUuid();

    // Generate random integer
    static int generateRandomInt(int min = 0, int max = 10000);

    // Get current timestamp (Unix seconds)
    static int64_t getTimestamp();

    // Get current ISO timestamp
    static std::string getIsoTimestamp();

private:
    // Regex pattern for variables: {{...}}
    static const std::regex variablePattern_;

    // Random number generator
    static std::mt19937& getRandomGenerator();
};
