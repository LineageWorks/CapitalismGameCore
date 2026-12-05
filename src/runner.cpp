// SPDX-License-Identifier: MPL-2.0

#include "capitalism/runner.hpp"

#include <charconv>
#include <cctype>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace capitalism::sim::cli {
namespace {

std::string lowercase(std::string value)
{
    for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

bool parse_id(const std::string& token, Id& value)
{
    unsigned long long parsed = 0;
    const auto result = std::from_chars(token.data(), token.data() + token.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != token.data() + token.size() ||
        parsed == 0 || parsed > std::numeric_limits<Id>::max()) return false;
    value = static_cast<Id>(parsed);
    return true;
}

bool parse_tick_count(const std::string& token, Tick& value)
{
    unsigned long long parsed = 0;
    const auto result = std::from_chars(token.data(), token.data() + token.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != token.data() + token.size() || parsed == 0) return false;
    value = static_cast<Tick>(parsed);
    return true;
}

bool parse_money(const std::string& token, Money& value)
{
    long long parsed = 0;
    const auto result = std::from_chars(token.data(), token.data() + token.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != token.data() + token.size() ||
        parsed < 0 || parsed > kMaxMarketPrice) return false;
    value = static_cast<Money>(parsed);
    return true;
}

bool valid_slot_name(const std::string& value)
{
    if (value.empty() || value.size() > 32) return false;
    for (unsigned char c : value)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    return true;
}

bool parse_product(const std::vector<std::string>& tokens, std::size_t begin,
    std::size_t end, Product& product)
{
    std::string name;
    for (std::size_t i = begin; i < end; ++i) {
        if (!name.empty()) name.push_back(' ');
        name += lowercase(tokens[i]);
    }
    for (unsigned i = 0; i <= static_cast<unsigned>(Product::FrozenFish); ++i) {
        const auto candidate = lowercase(std::string(product_name(static_cast<Product>(i))));
        if (name == candidate) {
            product = static_cast<Product>(i);
            return true;
        }
    }
    // Product names with spaces also accept common command-friendly separators.
    for (char& c : name) if (c == '_' || c == '-') c = ' ';
    for (unsigned i = 0; i <= static_cast<unsigned>(Product::FrozenFish); ++i) {
        if (name == lowercase(std::string(product_name(static_cast<Product>(i))))) {
            product = static_cast<Product>(i);
            return true;
        }
    }
    return false;
}

ParseResult failure(std::string message)
{
    return {std::nullopt, std::move(message)};
}

} // namespace

ParseResult parse_command(std::string_view line)
{
    std::istringstream input{std::string(line)};
    std::vector<std::string> tokens;
    for (std::string token; input >> token;) tokens.push_back(std::move(token));
    if (tokens.empty()) return failure("empty command");

    auto keyword = lowercase(tokens[0]);
    const bool runner_command = !keyword.empty() && keyword.front() == '/';
    if (runner_command) keyword.erase(keyword.begin());
    auto exact_arity = [&](std::size_t expected) {
        return tokens.size() == expected;
    };
    Command command;

    if ((runner_command && (keyword == "help" || keyword == "quit")) ||
        (!runner_command && (keyword == "status" || keyword == "factories" || keyword == "recipes" || keyword == "shipments"))) {
        if (!exact_arity(1)) return failure(keyword + " takes no arguments");
        if (runner_command && keyword == "help") command.type = CommandType::Help;
        else if (runner_command && keyword == "quit") command.type = CommandType::Quit;
        else if (keyword == "status") command.type = CommandType::Status;
        else if (keyword == "factories") command.type = CommandType::Factories;
        else if (keyword == "recipes") command.type = CommandType::Recipes;
        else command.type = CommandType::Shipments;
        return {command, {}};
    }

    if (keyword == "build") {
        if (!exact_arity(3)) return failure("build requires a company ID and chair recipe ID");
        if (!parse_id(tokens[1], command.id) || !parse_id(tokens[2], command.secondary_id))
            return failure("company and recipe IDs must be positive integers in range");
        command.type = CommandType::BuildFactory;
        return {command, {}};
    }

    if (keyword == "factory" || keyword == "inventory") {
        if (!exact_arity(2)) return failure(keyword + " requires exactly one ID");
        if (!parse_id(tokens[1], command.id)) return failure("ID must be a positive integer in range");
        command.type = keyword == "factory" ? CommandType::Factory : CommandType::Inventory;
        return {command, {}};
    }

    if (keyword == "tick") {
        if (tokens.size() > 2) return failure("tick accepts at most one count");
        command.type = CommandType::Tick;
        if (tokens.size() == 2 && !parse_tick_count(tokens[1], command.tick_count))
            return failure("tick count must be a positive integer");
        return {command, {}};
    }

    if (keyword == "module") {
        if (!exact_arity(3)) return failure("module requires an ID and enable or disable");
        if (!parse_id(tokens[1], command.id)) return failure("ID must be a positive integer in range");
        const auto action = lowercase(tokens[2]);
        if (action != "enable" && action != "disable") return failure("module action must be enable or disable");
        command.type = CommandType::SetModuleEnabled;
        command.enabled = action == "enable";
        return {command, {}};
    }

    if (keyword == "price") {
        if (tokens.size() < 4) return failure("price requires a module ID, product, and price");
        if (!parse_id(tokens[1], command.id)) return failure("ID must be a positive integer in range");
        if (!parse_money(tokens.back(), command.price)) return failure("price must be an integer from 0 through the supported maximum");
        if (!parse_product(tokens, 2, tokens.size() - 1, command.product))
            return failure("unknown product name");
        command.type = CommandType::SetSalePrice;
        return {command, {}};
    }

    if (keyword == "recipe") {
        if (!exact_arity(3)) return failure("recipe requires a module ID and recipe ID");
        if (!parse_id(tokens[1], command.id) || !parse_id(tokens[2], command.secondary_id))
            return failure("module and recipe IDs must be positive integers in range");
        command.type = CommandType::SetRecipe;
        return {command, {}};
    }

    if (keyword == "train") {
        if (!exact_arity(3)) return failure("train requires a company ID and skill points");
        if (!parse_id(tokens[1], command.id) || !parse_id(tokens[2], command.secondary_id))
            return failure("company ID and training points must be positive integers in range");
        command.type = CommandType::TrainLabor;
        return {command, {}};
    }

    if (runner_command && (keyword == "save" || keyword == "load")) {
        if (!exact_arity(2)) return failure(keyword + " requires exactly one save slot name");
        if (!valid_slot_name(tokens[1])) return failure("save slot must be 1-32 letters, digits, underscores, or hyphens");
        command.type = keyword == "save" ? CommandType::Save : CommandType::Load;
        command.slot = lowercase(tokens[1]);
        return {command, {}};
    }

    return failure("unknown command: " + tokens[0]);
}

namespace {

std::string json_string(std::string_view value)
{
    std::ostringstream out;
    out << '"';
    for (unsigned char c : value) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (c < 0x20) {
                static constexpr char hex[] = "0123456789abcdef";
                out << "\\u00" << hex[c >> 4] << hex[c & 0x0f];
            } else out << static_cast<char>(c);
        }
    }
    out << '"';
    return out.str();
}

std::string command_word(std::string_view line)
{
    std::istringstream in{std::string(line)};
    std::string word;
    in >> word;
    for (char& c : word) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return word;
}

std::string stock_json(const Inventory& inventory)
{
    std::ostringstream out;
    out << '{';
    bool first = true;
    for (const auto& item : inventory.stock_by_product()) {
        if (!first) out << ',';
        first = false;
        out << json_string(product_name(item.first)) << ':' << item.second;
    }
    out << '}';
    return out.str();
}

std::string product_costs_json(const Inventory& inventory)
{
    std::ostringstream out;
    out << '[';
    bool first = true;
    for (const auto& item : inventory.stock_by_product()) {
        if (!first) out << ',';
        first = false;
        out << "{\"product\":" << json_string(product_name(item.first))
            << ",\"quantity\":" << item.second
            << ",\"unit_cost\":" << inventory.unit_cost(item.first)
            << ",\"total_value\":" << inventory.stock_value(item.first)
            << ",\"quality\":" << unsigned(inventory.quality(item.first)) << '}';
    }
    out << ']';
    return out.str();
}

std::string module_json(const FactoryModule& module)
{
    std::ostringstream out;
    out << "{\"id\":" << module.id
        << ",\"name\":" << json_string(module.name)
        << ",\"type\":" << json_string(module_type_name(module.type))
        << ",\"enabled\":" << (module.enabled ? "true" : "false")
        << ",\"block_reason\":" << json_string(block_reason_name(module.block_reason))
        << ",\"block_detail\":" << json_string(module.block_detail);
    if (module.inventory) {
        const auto& inventory = *module.inventory;
        out << ",\"inventory\":{\"storage_type\":" << json_string(storage_type_name(inventory.storage_type()))
            << ",\"capacity\":" << inventory.capacity()
            << ",\"used_capacity\":" << inventory.used_capacity()
            << ",\"reserved_capacity\":" << inventory.reserved_capacity()
            << ",\"free_capacity\":" << inventory.free_capacity()
            << ",\"stock\":" << stock_json(inventory)
            << ",\"product_costs\":" << product_costs_json(inventory) << '}';
    } else out << ",\"inventory\":null";
    if (module.recipe_id) out << ",\"recipe_id\":" << *module.recipe_id;
    else out << ",\"recipe_id\":null";
    out << ",\"sale_offers\":[";
    bool first_offer = true;
    for (const auto& offer : module.sale_offers) {
        if (!first_offer) out << ',';
        first_offer = false;
        out << "{\"product\":" << json_string(product_name(offer.first))
            << ",\"unit_price\":" << offer.second.unit_price << '}';
    }
    out << ']';
    if (module.active_batch) {
        out << ",\"active_batch\":{\"recipe_id\":" << module.active_batch->recipe_id
            << ",\"start_tick\":" << module.active_batch->start_tick
            << ",\"finish_tick\":" << module.active_batch->finish_tick << ",\"output_costs\":[";
        bool first_cost = true;
        for (const auto& allocation : module.active_batch->output_cost_allocations)
            for (const auto& cost : allocation.second) {
                if (!first_cost) out << ',';
                first_cost = false;
                out << "{\"module_id\":" << allocation.first
                    << ",\"product\":" << json_string(product_name(cost.first))
                    << ",\"total_value\":" << cost.second << '}';
            }
        out << "]}";
    } else out << ",\"active_batch\":null";
    out << '}';
    return out.str();
}

std::string factory_json(const Simulation& simulation, const Factory& factory)
{
    std::ostringstream out;
    out << "{\"id\":" << factory.id << ",\"name\":" << json_string(factory.name)
        << ",\"owner_id\":" << factory.owner
        << ",\"cells_used\":" << static_cast<unsigned>(factory.used_cells)
        << ",\"cell_capacity\":" << static_cast<unsigned>(factory.cell_capacity)
        << ",\"modules\":[";
    bool first = true;
    for (const auto id : factory.modules) {
        if (!first) out << ',';
        first = false;
        out << module_json(simulation.module(id));
    }
    out << "]}";
    return out.str();
}

std::string factory_text(const Simulation& simulation, const Factory& factory)
{
    std::ostringstream out;
    out << "Factory " << factory.id << " - " << factory.name << " (cells "
        << static_cast<unsigned>(factory.used_cells) << '/' << static_cast<unsigned>(factory.cell_capacity) << ")\n";
    for (const auto id : factory.modules) {
        const auto& module = simulation.module(id);
        out << "  #" << module.id << ' ' << module.name << " [" << module_type_name(module.type) << ']';
        if (!module.enabled) out << " disabled";
        if (module.active_batch) {
            Money batch_value = 0;
            for (const auto& allocation : module.active_batch->output_cost_allocations)
                for (const auto& cost : allocation.second) batch_value += cost.second;
            out << " batch finishes tick " << module.active_batch->finish_tick
                << " output value " << format_dollars(batch_value);
        }
        if (module.recipe_id) out << " recipe #" << *module.recipe_id;
        if (module.inventory) {
            out << " capacity " << module.inventory->used_capacity() << '+'
                << module.inventory->reserved_capacity() << '/' << module.inventory->capacity();
            for (const auto& stock : module.inventory->stock_by_product())
        out << ' ' << product_name(stock.first) << '=' << stock.second << " (quality " << unsigned(module.inventory->quality(stock.first)) << ", unit cost "
                << format_dollars(module.inventory->unit_cost(stock.first)) << ", value "
                << format_dollars(module.inventory->stock_value(stock.first)) << ')';
        }
        for (const auto& offer : module.sale_offers)
            out << " offer " << product_name(offer.first) << " @ " << format_dollars(offer.second.unit_price);
        if (module.block_reason != BlockReason::None)
            out << " | " << block_reason_name(module.block_reason) << ": " << module.block_detail;
        out << '\n';
    }
    return out.str();
}

} // namespace

std::string CommandResult::to_jsonl() const
{
    std::ostringstream out;
    out << "{\"schema_version\":1,\"ok\":" << (ok ? "true" : "false")
        << ",\"cents_per_dollar\":" << kCentsPerDollar
        << ",\"command\":" << json_string(command)
        << ",\"tick\":" << tick
        << ",\"state_hash\":" << json_string(state_hash);
    if (ok) out << ",\"data\":" << data_json;
    else out << ",\"error\":{" << "\"message\":" << json_string(error) << '}';
    out << '}';
    return out.str();
}

Runner::Runner(Simulation simulation, std::filesystem::path save_directory)
    : simulation_(std::move(simulation)), save_directory_(std::move(save_directory)) {}

const Simulation& Runner::simulation() const { return simulation_; }

CommandResult Runner::process_line(std::string_view line)
{
    CommandResult result;
    result.command = command_word(line);
    auto parsed = parse_command(line);
    if (!parsed) {
        result.error = parsed.error;
        result.tick = simulation_.tick();
        result.state_hash = simulation_.state_hash();
        return result;
    }

    const auto& command = *parsed.command;
    result.ok = true;
    auto invalid = [&](std::string message) {
        result.ok = false;
        result.error = std::move(message);
    };
    std::ostringstream data;
    std::ostringstream text;

    const bool read_after_game_over = command.type == CommandType::Help ||
        command.type == CommandType::Status || command.type == CommandType::Factories || command.type == CommandType::Recipes ||
        command.type == CommandType::Factory || command.type == CommandType::Inventory ||
        command.type == CommandType::Shipments || command.type == CommandType::Save ||
        command.type == CommandType::Load || command.type == CommandType::Quit;
    if (simulation_.outcome() != GameOutcome::InProgress && !read_after_game_over) {
        invalid("game is over (" + std::string(game_outcome_name(simulation_.outcome())) +
            "); load a save to continue from an earlier state");
    } else {
    switch (command.type) {
    case CommandType::Help:
        data << "{\"runner_commands\":[\"/help\",\"/save <slot>\",\"/load <slot>\",\"/quit\"],\"game_commands\":[\"status\",\"factories\",\"recipes\",\"build <company-id> <chair-recipe-id>\",\"factory <id>\",\"inventory <module-id>\",\"shipments\",\"tick [count]\",\"module <id> enable|disable\",\"price <id> <product> <cents>\",\"recipe <module-id> <recipe-id>\",\"train <company-id> <skill-points>\"]}";
        text << "Runner: /help, /save <slot>, /load <slot>, /quit\n"
             << "Game: status, factories, recipes, build <company-id> <chair-recipe-id>, factory <id>, inventory <module-id>, shipments, tick [count], module <id> enable|disable, price <id> <product> <cents>, recipe <module-id> <recipe-id>, train <company-id> <skill-points>\n";
        break;
    case CommandType::Status: {
        const auto& stats = simulation_.stats();
        data << "{\"companies\":[";
        bool first_company = true;
        for (const auto& entry : simulation_.companies()) {
            const auto& company = entry.second;
            if (!first_company) data << ',';
            first_company = false;
            data << "{\"id\":" << company.id << ",\"name\":" << json_string(company.name)
                 << ",\"cash\":" << company.cash << ",\"starting_cash\":" << company.starting_cash
                 << ",\"net_profit\":" << (company.cash-company.starting_cash)
                 << ",\"revenue\":" << company.revenue
                 << ",\"expenses\":" << company.operating_expenses
                 << ",\"cost_of_goods_sold\":" << company.cost_of_goods_sold
                 << ",\"units_sold\":" << company.units_sold
                 << ",\"labor_skill\":" << company.labor_skill
                 << ",\"labor_experience_batches\":" << company.labor_experience_batches << '}';
        }
        data << "],\"outcome\":{\"status\":" << json_string(game_outcome_name(simulation_.outcome()))
             << ",\"company_id\":" << simulation_.outcome_company()
             << ",\"reason\":" << json_string(simulation_.outcome_message()) << '}'
             << ",\"profit_target\":" << simulation_.profit_target()
             << ",\"produced\":" << stats.units_produced
             << ",\"purchased\":" << stats.units_purchased
             << ",\"transferred\":" << stats.units_transferred
             << ",\"sold_b2b\":" << stats.units_sold_b2b
             << ",\"sold_b2c\":" << stats.units_sold_b2c
             << ",\"b2c_sold_by_demographic\":{\"rich\":" << stats.units_sold_rich
             << ",\"middle_class\":" << stats.units_sold_middle_class
             << ",\"poor\":" << stats.units_sold_poor << '}'
             << ",\"unfilled_demand\":" << stats.unfilled_market_demand
             << ",\"market_transport_costs\":" << stats.market_transport_costs
             << ",\"internal_transport_costs\":" << stats.internal_transport_costs
             << ",\"factory_count\":" << simulation_.factories().size()
             << ",\"shipment_count\":" << simulation_.shipments().size() << ",\"market_demographics\":[";
        bool first_market = true;
        for (const auto& entry : simulation_.market_demand_rules()) {
            if (entry.second.channel != SaleChannel::B2C) continue;
            if (!first_market) data << ',';
            first_market = false;
            const auto& rule = entry.second;
            data << "{\"channel\":" << json_string(rule.channel == SaleChannel::B2C ? "b2c" : "b2b")
                 << ",\"product\":" << json_string(product_name(rule.product))
                 << ",\"rich_percent\":" << unsigned(rule.rich_share_percent)
                 << ",\"middle_class_percent\":" << unsigned(rule.middle_class_share_percent)
                 << ",\"poor_percent\":" << unsigned(rule.poor_share_percent) << '}';
        }
        data << "]}";
        text << simulation_.summary();
        break;
    }
    case CommandType::Factories: {
        data << "{\"factories\":[";
        bool first = true;
        for (const auto& entry : simulation_.factories()) {
            const auto& factory = entry.second;
            if (!first) data << ',';
            first = false;
            data << "{\"id\":" << factory.id << ",\"name\":" << json_string(factory.name)
                 << ",\"cells_used\":" << static_cast<unsigned>(factory.used_cells)
                 << ",\"cell_capacity\":" << static_cast<unsigned>(factory.cell_capacity) << '}';
            text << "Factory " << factory.id << " - " << factory.name << " ("
                 << static_cast<unsigned>(factory.used_cells) << '/'
                 << static_cast<unsigned>(factory.cell_capacity) << " cells)\n";
        }
        data << "]}";
        break;
    }
    case CommandType::Recipes: {
        data << "{\"recipes\":[";
        bool first=true;
        for(const auto& entry:simulation_.recipes()){
            const auto& recipe=entry.second;
            if(!first)data << ',';
            first=false;
            auto write_products=[&](const std::map<Product,Quantity>& products){
                data << '[';
                bool first_product=true;
                for(const auto& product:products){
                    if(!first_product)data << ',';
                    first_product=false;
                    data << "{\"product\":" << json_string(product_name(product.first))
                         << ",\"quantity\":" << product.second << '}';
                }
                data << ']';
            };
            data << "{\"id\":" << recipe.id << ",\"name\":" << json_string(recipe.name) << ",\"inputs\":";
            write_products(recipe.inputs);
            data << ",\"outputs\":";
            write_products(recipe.outputs);
            data << ",\"duration_ticks\":" << recipe.duration_ticks
                 << ",\"processing_cost\":" << recipe.processing_cost << '}';
            text << "Recipe " << recipe.id << " - " << recipe.name << " | ";
            for(const auto& input:recipe.inputs)text << input.second << ' ' << product_name(input.first) << " + ";
            text << "-> ";
            for(const auto& output:recipe.outputs)text << output.second << ' ' << product_name(output.first) << ' ';
            text << "| " << recipe.duration_ticks << " ticks | processing " << format_dollars(recipe.processing_cost) << '\n';
        }
        data << "]}";
        break;
    }
    case CommandType::BuildFactory: {
        const auto factory_id=simulation_.build_chair_factory(command.id,command.secondary_id);
        if(!factory_id)invalid("factory build rejected: requires " + format_dollars(kFactoryConstructionCost + kFactoryMinimumCashReserve) +
            " cash, a chair recipe using beams and textiles, and an active chair market");
        else{
            data << "{\"factory_id\":" << factory_id->first << ",\"store_id\":" << factory_id->second
                 << ",\"company_id\":" << command.id
                 << ",\"recipe_id\":" << command.secondary_id << ",\"construction_cost\":" << kFactoryConstructionCost << '}';
            text << "Built factory " << factory_id->first << " and store " << factory_id->second
                 << " for company " << command.id
                 << " using recipe " << command.secondary_id << " (construction cost "
                 << format_dollars(kFactoryConstructionCost) << ").\n";
        }
        break;
    }
    case CommandType::Factory: {
        const auto found = simulation_.factories().find(command.id);
        if (found == simulation_.factories().end()) invalid("unknown factory ID");
        else { data << factory_json(simulation_, found->second); text << factory_text(simulation_, found->second); }
        break;
    }
    case CommandType::Inventory: {
        const auto found = simulation_.modules().find(command.id);
        if (found == simulation_.modules().end() || !found->second.inventory) invalid("unknown inventory module ID");
        else {
            const auto& inventory = *found->second.inventory;
            data << "{\"module_id\":" << found->first << ",\"name\":" << json_string(found->second.name)
                 << ",\"storage_type\":" << json_string(storage_type_name(inventory.storage_type()))
                 << ",\"capacity\":" << inventory.capacity() << ",\"used_capacity\":" << inventory.used_capacity()
                 << ",\"reserved_capacity\":" << inventory.reserved_capacity()
                 << ",\"free_capacity\":" << inventory.free_capacity() << ",\"stock\":" << stock_json(inventory)
                 << ",\"product_costs\":" << product_costs_json(inventory) << '}';
            text << found->second.name << " capacity " << inventory.used_capacity() << '+'
                 << inventory.reserved_capacity() << '/' << inventory.capacity() << '\n';
            for (const auto& item : inventory.stock_by_product())
                text << "  " << product_name(item.first) << ": " << item.second
                     << " | quality " << unsigned(inventory.quality(item.first))
                     << " | unit cost " << format_dollars(inventory.unit_cost(item.first))
                     << " | stock value " << format_dollars(inventory.stock_value(item.first)) << '\n';
        }
        break;
    }
    case CommandType::Shipments: {
        data << "{\"shipments\":[";
        bool first = true;
        for (const auto& entry : simulation_.shipments()) {
            const auto& shipment = entry.second;
            if (!first) data << ',';
            first = false;
            data << "{\"id\":" << shipment.id << ",\"source_inventory\":";
            if (shipment.source_inventory) data << *shipment.source_inventory; else data << "null";
            data << ",\"destination_inventory\":" << shipment.destination_inventory
                 << ",\"product\":" << json_string(product_name(shipment.product))
                 << ",\"quantity\":" << shipment.quantity << ",\"total_cost\":" << shipment.total_cost
                 << ",\"quality\":" << unsigned(shipment.quality)
                 << ",\"dispatch_tick\":" << shipment.dispatch_tick
                 << ",\"arrival_tick\":" << shipment.arrival_tick
                 << ",\"market_purchase\":" << (shipment.market_purchase ? "true" : "false") << '}';
            text << "Shipment " << shipment.id << ' ' << shipment.quantity << ' '
                 << product_name(shipment.product) << " (quality " << unsigned(shipment.quality) << ", cost " << format_dollars(shipment.total_cost)
                 << ") arrives tick " << shipment.arrival_tick << '\n';
        }
        data << "]}";
        if (first) text << "No shipments in transit.\n";
        break;
    }
    case CommandType::Tick:
        if (command.tick_count > 1'000'000) invalid("one tick command cannot advance more than 1000000 ticks");
        else {
            const Tick before = simulation_.tick();
            simulation_.run(command.tick_count);
            const Tick advanced = simulation_.tick() - before;
            data << "{\"requested\":" << command.tick_count << ",\"advanced\":" << advanced
                 << ",\"outcome\":" << json_string(game_outcome_name(simulation_.outcome())) << '}';
            text << "Advanced " << advanced << " tick(s); now at tick " << simulation_.tick() << ".\n";
            if (simulation_.outcome() != GameOutcome::InProgress)
                text << "Game over: " << game_outcome_name(simulation_.outcome()) << " — "
                     << simulation_.outcome_message() << "\n";
        }
        break;
    case CommandType::SetModuleEnabled:
        if (!simulation_.set_module_enabled(command.id, command.enabled)) invalid("unknown module ID");
        else {
            data << "{\"module\":" << module_json(simulation_.module(command.id)) << '}';
            text << "Module " << command.id << (command.enabled ? " enabled.\n" : " disabled.\n");
        }
        break;
    case CommandType::SetSalePrice:
        if (!simulation_.set_sale_price(command.id, command.product, command.price)) invalid("unknown sale module or product offer");
        else {
            data << "{\"module\":" << module_json(simulation_.module(command.id)) << '}';
            text << "Set " << product_name(command.product) << " price to " << format_dollars(command.price) << " on module " << command.id << ".\n";
        }
        break;
    case CommandType::SetRecipe:
        if (!simulation_.set_manufacturing_recipe(command.id, command.secondary_id))
            invalid("recipe change rejected: check module/recipe IDs and ensure no batch is running");
        else {
            data << "{\"module\":" << module_json(simulation_.module(command.id)) << '}';
            text << "Selected recipe " << command.secondary_id << " on module " << command.id << ".\n";
        }
        break;
    case CommandType::TrainLabor:
        if (!simulation_.train_labor(command.id, command.secondary_id))
            invalid("labor training rejected: check company ID, available skill range, and cash");
        else {
            const auto& company = simulation_.company(command.id);
            data << "{\"company_id\":" << company.id << ",\"labor_skill\":" << company.labor_skill
                 << ",\"training_cost\":" << static_cast<Money>(command.secondary_id) * kLaborTrainingCostPerSkillPoint << '}';
            text << "Trained company " << company.id << " to labor skill " << company.labor_skill << ".\n";
        }
        break;
    case CommandType::Save: {
        try {
            std::filesystem::create_directories(save_directory_);
            auto destination = save_directory_ / (command.slot + ".sav");
            auto temporary = destination;
            temporary += ".tmp";
            {
                std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
                if (!file) throw std::runtime_error("could not open temporary save file");
                simulation_.save(file);
                file.flush();
                if (!file) throw std::runtime_error("could not finish writing save file");
            }
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("could not replace save slot file");
#else
            std::error_code error;
            std::filesystem::rename(temporary, destination, error);
            if (error) throw std::runtime_error("could not replace save slot file: " + error.message());
#endif
            data << "{\"slot\":" << json_string(command.slot) << ",\"format_version\":" << Simulation::save_version << '}';
            text << "Saved game to slot '" << command.slot << "'.\n";
        } catch (const std::exception& error) {
            std::error_code ignored;
            std::filesystem::remove(save_directory_ / (command.slot + ".sav.tmp"), ignored);
            invalid(std::string("save failed: ") + error.what());
        }
        break;
    }
    case CommandType::Load: {
        try {
            const auto path = save_directory_ / (command.slot + ".sav");
            std::ifstream file(path, std::ios::binary);
            if (!file) throw std::runtime_error("save slot does not exist or cannot be opened");
            auto loaded = Simulation::load(file);
            simulation_ = std::move(loaded);
            data << "{\"slot\":" << json_string(command.slot) << ",\"loaded\":true}";
            text << "Loaded game from slot '" << command.slot << "' at tick " << simulation_.tick() << ".\n";
        } catch (const std::exception& error) {
            invalid(std::string("load failed: ") + error.what());
        }
        break;
    }
    case CommandType::Quit:
        result.quit = true;
        data << "{\"quit\":true}";
        text << "Goodbye.\n";
        break;
    }
    }

    if (result.ok) result.data_json = data.str();
    result.text = text.str();
    result.tick = simulation_.tick();
    result.state_hash = simulation_.state_hash();
    return result;
}

} // namespace capitalism::sim::cli
