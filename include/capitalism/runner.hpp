// SPDX-License-Identifier: MPL-2.0

/**
 * @file
 * @brief Simulation runner command handling and scenario selection for headless hosts.
 *
 * The runner maps text commands to simulation actions and supports a JSON
 * Lines response mode for programmatic hosts.
 */

#pragma once

#include "capitalism/simulation.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace capitalism::sim::cli {

enum class CommandType {
    Help,
    Status,
    Factories,
    Recipes,
    BuildFactory,
    Factory,
    Inventory,
    Shipments,
    Tick,
    SetModuleEnabled,
    SetSalePrice,
    SetRecipe,
    TrainLabor,
    Save,
    Load,
    Quit,
};

// Parsed commands contain only validated, typed arguments. Parsing itself never
// accesses or mutates a Simulation.
struct Command {
    CommandType type = CommandType::Help;
    Id id = 0;
    Id secondary_id = 0;
    Tick tick_count = 1;
    Product product = Product::Logs;
    Money price = 0;
    bool enabled = true;
    std::string slot;
};

struct ParseResult {
    std::optional<Command> command;
    std::string error;

    explicit operator bool() const { return command.has_value(); }
};

// Grammar is documented in NEXT_MILESTONE.md. Keywords and product names are
// case-insensitive; product names may use spaces, hyphens, or underscores.
ParseResult parse_command(std::string_view line);

struct CommandResult {
    bool ok = false;
    bool quit = false;
    std::string command;
    Tick tick = 0;
    std::string state_hash;
    std::string data_json = "null";
    std::string text;
    std::string error;

    std::string to_jsonl() const;
};

class Runner {
public:
    explicit Runner(Simulation simulation = Simulation::make_furniture_scenario(),
        std::filesystem::path save_directory = "saves");

    // Process exactly one input line. The returned observation is generated
    // from the same public Simulation state exposed to the human player.
    CommandResult process_line(std::string_view line);
    const Simulation& simulation() const;

private:
    Simulation simulation_;
    std::filesystem::path save_directory_;
};

} // namespace capitalism::sim::cli
