// SPDX-License-Identifier: MPL-2.0

#include "capitalism/runner.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace capitalism::sim;
using namespace capitalism::sim::cli;
std::size_t assertions = 0;

void require(bool condition, const std::string& message)
{
    ++assertions;
    if (!condition) throw std::runtime_error(message);
}

void test_read_only_commands()
{
    const std::vector<std::pair<std::string, CommandType>> cases = {
        {"/help", CommandType::Help}, {"STATUS", CommandType::Status},
        {"factories", CommandType::Factories}, {"recipes", CommandType::Recipes},
        {"shipments", CommandType::Shipments},
        {"/quit", CommandType::Quit}, {"/save slot_1", CommandType::Save},
        {"/load SLOT-2", CommandType::Load}, {"factory 42", CommandType::Factory},
        {"inventory 17", CommandType::Inventory},
    };
    for (const auto& item : cases) {
        auto parsed = parse_command(item.first);
        require(static_cast<bool>(parsed), "valid read/query command should parse: " + item.first);
        require(parsed.command->type == item.second, "command should produce the expected typed operation");
    }
    require(parse_command("factory 42").command->id == 42, "factory command should preserve its ID");
    require(parse_command("inventory 17").command->id == 17, "inventory command should preserve its ID");
    const auto build=parse_command("build 2 3");
    require(build&&build.command->type==CommandType::BuildFactory&&
        build.command->id==2&&build.command->secondary_id==3,
        "build command should preserve company and recipe IDs");
    require(parse_command("/load SLOT-2").command->slot == "slot-2", "save slots should normalize to lowercase");
}

void test_tick_and_actions()
{
    auto one_tick = parse_command("tick");
    require(one_tick && one_tick.command->type == CommandType::Tick, "tick without count should parse");
    require(one_tick.command->tick_count == 1, "tick without count should default to one tick");
    auto several = parse_command("tick 250");
    require(several && several.command->tick_count == 250, "tick count should be parsed");

    auto disable = parse_command("module 7 DISABLE");
    require(disable && disable.command->type == CommandType::SetModuleEnabled, "module action should parse case-insensitively");
    require(disable.command->id == 7 && !disable.command->enabled, "disable action should carry ID and disabled state");
    auto enable = parse_command("module 8 enable");
    require(enable && enable.command->enabled, "enable action should carry enabled state");

    auto price = parse_command("price 9 Chairs 125");
    require(price && price.command->type == CommandType::SetSalePrice, "sale price command should parse");
    require(price.command->id == 9 && price.command->product == Product::Chairs && price.command->price == 125,
        "sale price command should preserve all typed arguments");
    auto spaced_product = parse_command("price 9 Frozen Fish 200");
    require(spaced_product && spaced_product.command->product == Product::FrozenFish,
        "multiword product names should parse");
    auto separated_product = parse_command("price 9 frozen_fish 200");
    require(separated_product && separated_product.command->product == Product::FrozenFish,
        "underscored product names should parse");

    auto recipe = parse_command("recipe 8 3");
    require(recipe && recipe.command->type == CommandType::SetRecipe, "recipe change should parse");
    require(recipe.command->id == 8 && recipe.command->secondary_id == 3,
        "recipe command should preserve module and recipe IDs");
    auto training = parse_command("train 2 15");
    require(training && training.command->type == CommandType::TrainLabor &&
        training.command->id == 2 && training.command->secondary_id == 15,
        "labor training command should parse company and skill points");
}

void test_invalid_commands_are_rejected()
{
    const std::vector<std::string> invalid = {
        "", "   ", "unknown", "help now", "status 1", "factory", "factory 0",
        "factory -1", "factory 4294967296", "inventory 1 extra", "tick 0", "tick -1",
        "tick nope", "tick 1 extra", "module 1", "module 1 pause", "module 0 enable",
        "price 1 Chairs", "price 1 NotAProduct 10", "price 1 Chairs -1",
        "price 1 Chairs 1000000001", "recipe 1", "recipe 1 0", "recipe 1 nope", "train 1", "train 1 0",
        "build", "build 1", "build 0 1", "build 1 0", "build 1 no",
        "help", "quit", "save slot_1", "load SLOT-2", "/save", "/load",
        "/save ../outside", "/load slot/path",
    };
    for (const auto& text : invalid) {
        const auto parsed = parse_command(text);
        require(!parsed, "invalid command should fail: " + text);
        require(!parsed.error.empty(), "parse failure should provide a useful error");
    }
}

void test_runner_queries_and_actions()
{
    Runner runner;
    const auto initial_hash = runner.simulation().state_hash();
    for (const auto& query : {"status", "factories", "factory 1", "inventory 1", "shipments", "/help"}) {
        const auto response = runner.process_line(query);
        require(response.ok, std::string("query should succeed: ") + query);
        require(runner.simulation().state_hash() == initial_hash,
            std::string("read-only query must not mutate simulation: ") + query);
    }
    require(!runner.process_line("factory 999").ok, "unknown factory should return a command error");
    require(runner.simulation().state_hash() == initial_hash, "failed query must not mutate simulation");

    ModuleId sale_id = 0;
    ModuleId production_id = 0;
    for (const auto& entry : runner.simulation().modules()) {
        if (entry.second.type == ModuleType::B2CSale) sale_id = entry.first;
        if (entry.second.type == ModuleType::Manufacturing) production_id = entry.first;
    }
    require(sale_id != 0 && production_id != 0, "default scenario should contain sale and manufacturing modules");
    auto changed = runner.process_line("price " + std::to_string(sale_id) + " Chairs 130");
    require(changed.ok && changed.data_json.find("130") != std::string::npos,
        "valid price action should report the changed module");
    const auto cash_before_training = runner.simulation().company(1).cash;
    const auto trained = runner.process_line("train 1 2");
    require(trained.ok && runner.simulation().company(1).labor_skill == 52 &&
        runner.simulation().company(1).cash == cash_before_training - 2 * kLaborTrainingCostPerSkillPoint,
        "training action should improve labor skill and deduct the configured training cost");
    require(trained.data_json.find("labor_skill") != std::string::npos,
        "training action should report the resulting skill in its observation");
    require(!runner.process_line("price " + std::to_string(sale_id) + " Logs 12").ok,
        "price action should reject products not offered by that module");
    auto disabled = runner.process_line("module " + std::to_string(sale_id) + " disable");
    require(disabled.ok && !runner.simulation().module(sale_id).enabled,
        "module action should delegate to simulation and disable the module");
    require(!runner.process_line("recipe " + std::to_string(sale_id) + " 1").ok,
        "recipe action should reject non-manufacturing modules");
    const auto before_invalid = runner.simulation().state_hash();
    require(!runner.process_line("module 999 enable").ok, "unknown module action should fail");
    require(runner.simulation().state_hash() == before_invalid, "rejected action must preserve state hash");

    const auto before_tick = runner.simulation().tick();
    auto advanced = runner.process_line("tick 7");
    require(advanced.ok && runner.simulation().tick() == before_tick + 7,
        "tick action should advance the requested number of ticks");
    const auto before_huge_tick = runner.simulation().state_hash();
    require(!runner.process_line("tick 1000001").ok, "runner should reject unbounded single commands");
    require(runner.simulation().state_hash() == before_huge_tick,
        "rejected oversized tick command must not advance the simulation");
    require(runner.process_line("/quit").quit, "slash-prefixed runner quit should return a quit signal");
}

void test_jsonl_contract_and_escaping()
{
    Simulation simulation;
    const auto company = simulation.create_company("Quoted \"Company\"\\Name", 100);
    const auto factory_id = simulation.create_factory("Line\nBreak", company, 2);
    const auto inventory_id = simulation.add_inventory_cell(factory_id, "Quoted \"Stock\"\\Bin", StorageType::Generic, 10);
    Runner runner(std::move(simulation));
    const auto response = runner.process_line("factories");
    const auto json = response.to_jsonl();
    require(json.find("\"schema_version\":1") != std::string::npos, "JSONL should identify schema version 1");
    require(json.find("\"cents_per_dollar\":100") != std::string::npos, "JSONL declares its currency unit");
    require(format_dollars(1000) == "$10.00" && format_dollars(1) == "$0.01" &&
        format_dollars(-1) == "-$0.01", "human currency formatting is exact");
    require(json.find("\"ok\":true") != std::string::npos, "JSONL should expose success status");
    require(json.find("Line\\nBreak") != std::string::npos, "JSONL should escape control characters in names");
    const auto status=runner.process_line("status");
    require(status.data_json.find("b2c_sold_by_demographic")!=std::string::npos&&
        status.data_json.find("market_demographics")!=std::string::npos,
        "status observations should expose B2C segment sales and configured demographic shares");
    const auto inventory = runner.process_line("inventory " + std::to_string(inventory_id)).to_jsonl();
    require(inventory.find("Quoted \\\"Stock\\\"\\\\Bin") != std::string::npos,
        "JSONL should escape quotes and backslashes in names");
    const auto error = runner.process_line("factory 999").to_jsonl();
    require(error.find("\"ok\":false") != std::string::npos && error.find("\"error\":") != std::string::npos,
        "failed command should have a structured error response");
    require(error.find("\"state_hash\":") != std::string::npos,
        "failed command response should include the unchanged state hash");
}

long long json_integer(const std::string& json,const std::string& key)
{
    const auto marker="\""+key+"\":";
    const auto position=json.find(marker);
    if(position==std::string::npos)throw std::runtime_error("agent observation is missing integer field: "+key);
    std::size_t consumed=0;
    const auto value=std::stoll(json.substr(position+marker.size()),&consumed);
    if(consumed==0)throw std::runtime_error("agent observation has invalid integer field: "+key);
    return value;
}

Id json_named_object_id(const std::string& json,const std::string& name)
{
    const auto marker="\"name\":\""+name+"\"";
    const auto name_position=json.find(marker);
    if(name_position==std::string::npos)throw std::runtime_error("agent could not find observed object: "+name);
    const auto id_marker=json.rfind("\"id\":",name_position);
    if(id_marker==std::string::npos)throw std::runtime_error("agent observation object has no preceding ID: "+name);
    std::size_t consumed=0;
    const auto value=std::stoul(json.substr(id_marker+5),&consumed);
    if(consumed==0||value==0||value>std::numeric_limits<Id>::max())
        throw std::runtime_error("agent observation has invalid object ID: "+name);
    return static_cast<Id>(value);
}

Quantity json_chair_stock(const std::string& json)
{
    const std::string marker="\"Chairs\":";
    const auto position=json.find(marker);
    if(position==std::string::npos)return 0;
    return static_cast<Quantity>(std::stoll(json.substr(position+marker.size())));
}

struct AgentPlayRecord {
    std::string state_hash;
    std::vector<std::string> action_trace;
    Tick final_tick=0;
    long long net_profit=0;
    std::string outcome;
};

AgentPlayRecord run_scripted_policy()
{
    Runner runner;
    std::vector<std::string> trace;

    // The policy discovers target IDs from public observations; it does not
    // read Simulation state directly while deciding what to do.
    const auto factories=runner.process_line("factories");
    require(factories.ok,"agent should be able to observe available factories");
    const auto store_id=json_named_object_id(factories.data_json,"Downtown Furniture Store");
    const auto store=runner.process_line("factory "+std::to_string(store_id));
    require(store.ok,"agent should be able to inspect the furniture store");
    const auto inventory=json_named_object_id(store.data_json,"Retail chair inventory");
    const auto sale=json_named_object_id(store.data_json,"Local chair sales");

    Money current_price=120;
    Quantity previous_sales=0;
    for(int turn=0;turn<12;++turn){
        const std::string tick_action="tick 100";
        const auto tick=runner.process_line(tick_action);
        require(tick.ok,"agent should be able to advance a bounded simulation window");
        trace.push_back(tick_action);

        const auto status=runner.process_line("status");
        const auto stock=runner.process_line("inventory "+std::to_string(inventory));
        require(status.ok&&stock.ok,"agent should receive status and stock observations");
        const auto total_sales=static_cast<Quantity>(json_integer(status.data_json,"sold_b2c"));
        const auto chairs=json_chair_stock(stock.data_json);

        // Simple feedback policy: discount if finished chairs are backing up;
        // if stock is empty and sales continue, raise price to improve margin.
        Money target_price=current_price;
        if(chairs>=2)target_price=100;
        else if(chairs==0&&total_sales>previous_sales)target_price=130;
        previous_sales=total_sales;
        if(target_price!=current_price){
            const std::string action="price "+std::to_string(sale)+" Chairs "+std::to_string(target_price);
            require(runner.process_line(action).ok,"agent price decision should be accepted by the public CLI");
            trace.push_back(action);
            current_price=target_price;
        }
    }

    const auto final_status=runner.process_line("status");
    require(final_status.ok,"agent should be able to inspect the final score and outcome");
    return {final_status.state_hash,std::move(trace),final_status.tick,
        json_integer(final_status.data_json,"net_profit"),
        final_status.data_json.find("\"status\":\"in_progress\"")!=std::string::npos
            ? "in_progress"
            : final_status.data_json.find("\"status\":\"won\"")!=std::string::npos ? "won" : "lost"};
}

void test_agent_uses_observations_actions_and_replays_deterministically()
{
    const auto first=run_scripted_policy();
    const auto second=run_scripted_policy();
    require(first.final_tick==1200,"agent should advance the scenario through twelve decision windows");
    require(first.action_trace==second.action_trace,"agent should produce the same action trace on replay");
    require(first.state_hash==second.state_hash,"replayed agent actions should reproduce the final state hash");
    require(first.net_profit==second.net_profit&&first.outcome==second.outcome,
        "replayed agent should reproduce its score and game outcome");
    require(std::any_of(first.action_trace.begin(),first.action_trace.end(),[](const std::string& action){
        return action.rfind("price ",0)==0;
    }),"observations should lead the agent to take at least one meaningful price action");
}

void test_product_costs_are_visible_in_cli_observations()
{
    Runner runner;
    require(runner.process_line("tick 100").ok, "default scenario should advance to a cost-reporting state");
    const auto inventory = runner.process_line("inventory 3");
    require(inventory.ok, "default furniture inventory should be inspectable");
    require(inventory.data_json.find("\"product_costs\"") != std::string::npos &&
        inventory.data_json.find("\"unit_cost\":") != std::string::npos &&
        inventory.data_json.find("\"total_value\":") != std::string::npos,
        "JSON inventory observation should report unit cost and total product value");
    require(inventory.text.find("unit cost") != std::string::npos &&
        inventory.text.find("stock value") != std::string::npos,
        "human inventory view should report unit cost and stock value");
    const auto status = runner.process_line("status");
    require(status.data_json.find("\"cost_of_goods_sold\":") != std::string::npos,
        "company status should expose informational COGS");
}

void test_agents_can_inspect_recipes_and_build_recipe_selected_chair_factories()
{
    Runner runner(Simulation::make_recipe_competition_scenario());
    const auto recipes=runner.process_line("recipes");
    require(recipes.ok&&recipes.data_json.find("\"name\":\"Express chair\"")!=std::string::npos&&
        recipes.data_json.find("\"duration_ticks\":3")!=std::string::npos&&
        recipes.data_json.find("\"processing_cost\":22")!=std::string::npos,
        "recipe catalog should expose recipe inputs, outputs, duration and processing cost to agents");

    const auto before=runner.simulation().company(1).cash;
    const auto built=runner.process_line("build 1 3");
    require(built.ok&&built.data_json.find("\"factory_id\":7")!=std::string::npos&&
        built.data_json.find("\"store_id\":8")!=std::string::npos&&
        built.data_json.find("\"construction_cost\":25000")!=std::string::npos,
        "agent should be able to build a recipe-selected chair factory and receive its store ID");
    require(runner.simulation().company(1).cash==before-kFactoryConstructionCost&&
        runner.simulation().company(1).operating_expenses==kFactoryConstructionCost,
        "factory construction should be charged and included in company expenses");
    require(runner.simulation().factories().size()==8&&runner.simulation().factory(7).owner==1&&runner.simulation().factory(8).owner==1,
        "new production facility and retail store should belong to the requesting company");
    const auto& factory=runner.simulation().factory(7);
    unsigned lines=0,market_inputs=0;
    bool express_selected=false,consumer_outlet=false,store_transfer=false;
    for(const auto module_id:factory.modules){
        const auto& module=runner.simulation().module(module_id);
        if(module.type==ModuleType::Manufacturing){++lines;express_selected=express_selected||module.recipe_id==3;}
        if(module.type==ModuleType::MarketInput)++market_inputs;
        if(module.type==ModuleType::B2CSale)consumer_outlet=true;
        if(module.type==ModuleType::InternalSale)store_transfer=module.internal_transfer->target_stock.count(Product::Chairs)!=0;
    }
    bool store_has_consumer_outlet=false;
    for(const auto module_id:runner.simulation().factory(8).modules)
        store_has_consumer_outlet=store_has_consumer_outlet||runner.simulation().module(module_id).type==ModuleType::B2CSale;
    require(lines==2&&market_inputs==2&&express_selected&&!consumer_outlet&&store_transfer&&store_has_consumer_outlet,
        "expansion should put production in the factory and consumer sales in a separately supplied store");

    const auto denied=runner.process_line("build 1 3");
    require(!denied.ok&&runner.simulation().factories().size()==8,
        "agent should not be able to build if construction would violate its minimum cash reserve");
    const auto wrong_recipe=runner.process_line("build 1 999");
    require(!wrong_recipe.ok&&runner.simulation().factories().size()==8,
        "non-chair recipe should be rejected without partial factory creation");
}

void test_cli_save_load_slots_round_trip_and_overwrite()
{
    static unsigned directory_index = 0;
    auto directory = std::filesystem::temp_directory_path() /
        ("capitalism-cli-save-test-" + std::to_string(++directory_index));
    while (std::filesystem::exists(directory))
        directory = std::filesystem::temp_directory_path() /
            ("capitalism-cli-save-test-" + std::to_string(++directory_index));
    std::filesystem::create_directories(directory);
    try {
        Runner runner(Simulation::make_furniture_scenario(), directory / "slots");
        require(runner.process_line("tick 37").ok, "fixture should advance before saving");
        const auto first_hash = runner.simulation().state_hash();
        const auto help = runner.process_line("/help");
        require(help.ok && help.text.find("/save <slot>") != std::string::npos &&
            help.text.find("/load <slot>") != std::string::npos &&
            help.text.find("Runner:") != std::string::npos && help.text.find("Game:") != std::string::npos,
            "help should distinguish runner controls from game commands");
        const auto saved = runner.process_line("/save QuickSlot");
        require(saved.ok && saved.text.find("quickslot") != std::string::npos,
            "save command should create a normalized named slot");
        require(std::filesystem::exists(directory / "slots" / "quickslot.sav"),
            "slot should be written beneath the configured save directory");
        {
            std::ifstream file(directory / "slots" / "quickslot.sav", std::ios::binary);
            std::string header;
            std::getline(file, header);
            require(header == "CAPITALISM_SIM_SAVE 6", "CLI save should use the versioned core format");
        }

        require(runner.process_line("tick 10").ok, "game should continue after a save");
        require(runner.simulation().state_hash() != first_hash, "advancing after save should change the live state");
        require(runner.process_line("/load quickslot").ok, "slash-prefixed load command should restore a named slot");
        require(runner.simulation().state_hash() == first_hash, "load should restore the exact saved state");

        require(runner.process_line("tick 5").ok, "fixture should change before overwriting a slot");
        const auto replacement_hash = runner.simulation().state_hash();
        require(runner.process_line("/save quickslot").ok, "saving an existing slot should replace it safely");
        runner.process_line("tick 2");
        require(runner.process_line("/load quickslot").ok, "overwritten slot should remain loadable");
        require(runner.simulation().state_hash() == replacement_hash,
            "overwriting a slot should replace its prior saved state");

        const auto before_missing_load = runner.simulation().state_hash();
        require(!runner.process_line("/load absent").ok, "missing slots should return a failure");
        require(runner.simulation().state_hash() == before_missing_load,
            "failed load must leave current game state unchanged");
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
        throw;
    }
    std::filesystem::remove_all(directory);
}

void test_cli_reports_terminal_outcome_and_prevents_continuing()
{
    Simulation simulation;
    const auto company=simulation.create_company("Player",10);
    const auto factory=simulation.create_factory("Factory",company,4);
    const auto stock=simulation.add_inventory_cell(factory,"Stock",StorageType::Generic,10);
    simulation.add_market_input_cell(factory,"Unaffordable order",stock,Product::Chairs,1,1,11,1);
    Runner runner(std::move(simulation));

    const auto tick=runner.process_line("tick 50");
    require(tick.ok&&tick.data_json.find("\"advanced\":1")!=std::string::npos&&
        tick.data_json.find("\"outcome\":\"lost\"")!=std::string::npos,
        "tick result should stop at and report the unaffordable-spending loss");
    require(runner.simulation().outcome()==GameOutcome::Lost,
        "runner should expose the simulation's terminal loss state");
    const auto frozen_tick=runner.simulation().tick();
    const auto blocked=runner.process_line("tick 1");
    require(!blocked.ok&&runner.simulation().tick()==frozen_tick,
        "runner should reject further simulation actions after game over");
    const auto status=runner.process_line("status");
    require(status.ok&&status.data_json.find("\"status\":\"lost\"")!=std::string::npos,
        "status should remain inspectable and report terminal outcome");
}

} // namespace

int main()
{
    try {
        test_read_only_commands();
        test_tick_and_actions();
        test_invalid_commands_are_rejected();
        test_runner_queries_and_actions();
        test_jsonl_contract_and_escaping();
        test_agent_uses_observations_actions_and_replays_deterministically();
        test_product_costs_are_visible_in_cli_observations();
        test_agents_can_inspect_recipes_and_build_recipe_selected_chair_factories();
        test_cli_save_load_slots_round_trip_and_overwrite();
        test_cli_reports_terminal_outcome_and_prevents_continuing();
        std::cout << "Passed runner parser tests with " << assertions << " assertions.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Runner test failure after " << assertions << " assertions: " << error.what() << '\n';
        return 1;
    }
}
