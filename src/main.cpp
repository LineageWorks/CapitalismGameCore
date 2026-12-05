// SPDX-License-Identifier: MPL-2.0

#include "capitalism/runner.hpp"

#include <iostream>
#include <string>
#include <utility>

int main(int argc, char** argv)
{
    using namespace capitalism::sim::cli;

    bool jsonl = false;
    bool recipe_competition = false;
    for(int i=1;i<argc;++i){
        const std::string argument(argv[i]);
        if(argument=="--jsonl")jsonl=true;
        else if(argument=="--scenario"&&i+1<argc&&std::string(argv[i+1])=="recipe-competition"){
            recipe_competition=true;
            ++i;
        }else{
            std::cerr << "Usage: simulation_runner [--jsonl] [--scenario recipe-competition]\n";
            return 2;
        }
    }

    auto simulation=recipe_competition
        ? capitalism::sim::Simulation::make_recipe_competition_scenario()
        : capitalism::sim::Simulation::make_furniture_scenario();
    Runner runner(std::move(simulation));
    if (!jsonl) {
        std::cout << "Capitalism Core Simulator — type '/help' for commands.\n";
        if(recipe_competition)
            std::cout << "Three competing firms, one shared regional market. Simulation advances only when requested.\n";
        else
            std::cout << "One player, one region. Simulation advances only when requested.\n";
    }

    for (std::string line; std::getline(std::cin, line);) {
        const auto result = runner.process_line(line);
        if (jsonl) std::cout << result.to_jsonl() << '\n';
        else if (result.ok) std::cout << result.text;
        else std::cout << "Error: " << result.error << '\n';
        if (!result.ok && !jsonl) std::cout << "Type '/help' to see valid commands.\n";
        if (result.quit) break;
    }
    return 0;
}
