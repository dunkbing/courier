#pragma once

#include <chrono>
#include <string>
#include <vector>

struct EnvVariable {
    std::string key;
    std::string initialValue; // Persisted value
    std::string currentValue; // Runtime value (starts as initialValue)
    bool enabled = true;
    bool isSecret = false; // Mask in UI if true

    EnvVariable() = default;
    EnvVariable(std::string k, std::string v, bool secret = false)
        : key(std::move(k)), initialValue(v), currentValue(std::move(v)), isSecret(secret) {}

    // Reset current value to initial value
    void reset() {
        currentValue = initialValue;
    }

    // Get display value (masked if secret)
    [[nodiscard]] std::string getDisplayValue() const {
        if (isSecret && !currentValue.empty()) {
            return std::string(currentValue.size(), '*');
        }
        return currentValue;
    }
};

struct Environment {
    std::string id;
    std::string name;
    std::vector<EnvVariable> variables;
    int workspaceId = 1;
    bool isActive = false;
    std::chrono::system_clock::time_point created;

    // Runtime state (not persisted)
    bool expanded = false;

    Environment() : created(std::chrono::system_clock::now()) {}

    Environment(std::string envId, std::string envName)
        : id(std::move(envId)), name(std::move(envName)),
          created(std::chrono::system_clock::now()) {}

    // Get variable value by key
    [[nodiscard]] std::string get(const std::string& key) const {
        for (const auto& var : variables) {
            if (var.enabled && var.key == key) {
                return var.currentValue;
            }
        }
        return "";
    }

    // Set variable value (creates if not exists)
    void set(const std::string& key, const std::string& value) {
        for (auto& var : variables) {
            if (var.key == key) {
                var.currentValue = value;
                return;
            }
        }
        // Create new variable
        variables.emplace_back(key, value);
    }

    // Check if variable exists
    [[nodiscard]] bool has(const std::string& key) const {
        for (const auto& var : variables) {
            if (var.enabled && var.key == key) {
                return true;
            }
        }
        return false;
    }

    // Add a new variable
    void addVariable(EnvVariable var) {
        variables.push_back(std::move(var));
    }

    // Remove a variable by key
    bool removeVariable(const std::string& key) {
        auto it = std::remove_if(variables.begin(), variables.end(),
                                 [&key](const EnvVariable& v) { return v.key == key; });
        if (it != variables.end()) {
            variables.erase(it, variables.end());
            return true;
        }
        return false;
    }

    // Reset all variables to initial values
    void resetAll() {
        for (auto& var : variables) {
            var.reset();
        }
    }

    // Find variable by key
    [[nodiscard]] EnvVariable* findVariable(const std::string& key) {
        for (auto& var : variables) {
            if (var.key == key) {
                return &var;
            }
        }
        return nullptr;
    }

    // Get all enabled variables as a map-like structure
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> getEnabledVariables() const {
        std::vector<std::pair<std::string, std::string>> result;
        for (const auto& var : variables) {
            if (var.enabled) {
                result.emplace_back(var.key, var.currentValue);
            }
        }
        return result;
    }
};

// Global variables (not tied to any environment)
struct GlobalVariables {
    std::vector<EnvVariable> variables;

    std::string get(const std::string& key) const {
        for (const auto& var : variables) {
            if (var.enabled && var.key == key) {
                return var.currentValue;
            }
        }
        return "";
    }

    void set(const std::string& key, const std::string& value) {
        for (auto& var : variables) {
            if (var.key == key) {
                var.currentValue = value;
                return;
            }
        }
        variables.emplace_back(key, value);
    }

    bool has(const std::string& key) const {
        for (const auto& var : variables) {
            if (var.enabled && var.key == key) {
                return true;
            }
        }
        return false;
    }
};
