#include "http/variable_resolver.hpp"
#include <chrono>
#include <iomanip>
#include <sstream>

const std::regex VariableResolver::variablePattern_(R"(\{\{([^}]+)\}\})");

std::mt19937& VariableResolver::getRandomGenerator() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    return gen;
}

std::string VariableResolver::resolve(const std::string& text, const Environment* env,
                                      const GlobalVariables* globals) {
    if (text.empty() || !containsVariables(text)) {
        return text;
    }

    std::string result = text;
    std::smatch match;
    std::string::const_iterator searchStart = result.cbegin();

    // Process all matches
    std::string processed;
    size_t lastPos = 0;

    auto it = std::sregex_iterator(result.begin(), result.end(), variablePattern_);
    auto end = std::sregex_iterator();

    for (; it != end; ++it) {
        match = *it;

        // Append text before match
        processed += result.substr(lastPos, match.position() - lastPos);
        lastPos = match.position() + match.length();

        std::string varName = match[1].str();
        std::string value;

        // Check for built-in variables (start with $)
        if (varName.starts_with("$")) {
            value = resolveBuiltIn(varName);
        }
        // Check environment variables
        else if (env && env->has(varName)) {
            value = env->get(varName);
        }
        // Check global variables
        else if (globals && globals->has(varName)) {
            value = globals->get(varName);
        }
        // Variable not found - keep original placeholder
        else {
            value = match[0].str();
        }

        processed += value;
    }

    // Append remaining text
    processed += result.substr(lastPos);

    return processed;
}

std::string VariableResolver::resolveBuiltIn(const std::string& varName) {
    if (varName == "$uuid" || varName == "$guid") {
        return generateUuid();
    }
    if (varName == "$timestamp") {
        return std::to_string(getTimestamp());
    }
    if (varName == "$isoTimestamp") {
        return getIsoTimestamp();
    }
    if (varName == "$randomInt") {
        return std::to_string(generateRandomInt());
    }
    if (varName.starts_with("$randomInt:")) {
        // Parse range: $randomInt:min:max
        std::string params = varName.substr(11); // After "$randomInt:"
        size_t colonPos = params.find(':');
        if (colonPos != std::string::npos) {
            try {
                int min = std::stoi(params.substr(0, colonPos));
                int max = std::stoi(params.substr(colonPos + 1));
                return std::to_string(generateRandomInt(min, max));
            } catch (...) {
                return std::to_string(generateRandomInt());
            }
        }
    }
    if (varName == "$randomString") {
        // Generate random alphanumeric string
        static const char charset[] = "0123456789"
                                      "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                      "abcdefghijklmnopqrstuvwxyz";
        std::string result;
        std::uniform_int_distribution<> dist(0, sizeof(charset) - 2);
        for (int i = 0; i < 16; ++i) {
            result += charset[dist(getRandomGenerator())];
        }
        return result;
    }
    if (varName == "$randomEmail") {
        std::string user;
        static const char charset[] = "abcdefghijklmnopqrstuvwxyz";
        std::uniform_int_distribution<> dist(0, sizeof(charset) - 2);
        for (int i = 0; i < 8; ++i) {
            user += charset[dist(getRandomGenerator())];
        }
        return user + "@example.com";
    }
    if (varName == "$randomBoolean") {
        std::uniform_int_distribution<> dist(0, 1);
        return dist(getRandomGenerator()) ? "true" : "false";
    }

    // Unknown built-in variable
    return "{{" + varName + "}}";
}

bool VariableResolver::containsVariables(const std::string& text) {
    return text.find("{{") != std::string::npos;
}

std::vector<std::string> VariableResolver::extractVariableNames(const std::string& text) {
    std::vector<std::string> names;

    auto it = std::sregex_iterator(text.begin(), text.end(), variablePattern_);
    auto end = std::sregex_iterator();

    for (; it != end; ++it) {
        names.push_back((*it)[1].str());
    }

    return names;
}

std::string VariableResolver::generateUuid() {
    std::uniform_int_distribution<> dist(0, 15);
    std::uniform_int_distribution<> dist2(8, 11);

    std::stringstream ss;
    ss << std::hex;

    for (int i = 0; i < 8; i++) {
        ss << dist(getRandomGenerator());
    }
    ss << "-";
    for (int i = 0; i < 4; i++) {
        ss << dist(getRandomGenerator());
    }
    ss << "-4"; // Version 4
    for (int i = 0; i < 3; i++) {
        ss << dist(getRandomGenerator());
    }
    ss << "-";
    ss << dist2(getRandomGenerator()); // Variant
    for (int i = 0; i < 3; i++) {
        ss << dist(getRandomGenerator());
    }
    ss << "-";
    for (int i = 0; i < 12; i++) {
        ss << dist(getRandomGenerator());
    }

    return ss.str();
}

int VariableResolver::generateRandomInt(int min, int max) {
    std::uniform_int_distribution<> dist(min, max);
    return dist(getRandomGenerator());
}

int64_t VariableResolver::getTimestamp() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

std::string VariableResolver::getIsoTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::stringstream ss;
    ss << std::put_time(std::gmtime(&time), "%Y-%m-%dT%H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count() << 'Z';

    return ss.str();
}
