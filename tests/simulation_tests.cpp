// SPDX-License-Identifier: MPL-2.0

#include "capitalism/simulation.hpp"

#include <cstdlib>
#include <algorithm>
#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <sstream>
#include <string>

namespace {

using namespace capitalism::sim;
std::size_t assertion_count=0;

void require(bool condition, const std::string& message)
{
    ++assertion_count;
    if (!condition) throw std::runtime_error(message);
}

template <typename F>
void require_throws(F&& action, const std::string& message)
{
    bool threw = false;
    try { action(); } catch (const std::exception&) { threw = true; }
    require(threw, message);
}

struct BasicNetwork {
    Simulation simulation;
    CompanyId company;
    FactoryId factory;

    explicit BasicNetwork(Money cash = 1000)
    {
        company = simulation.create_company("Test Company", cash);
        factory = simulation.create_factory("Test Factory", company, kMaxFactoryCells);
    }
};

void test_inventory_compatibility_capacity_and_reservations()
{
    Inventory generic(StorageType::Generic, 20);
    require(generic.add_stock(Product::Logs, 7), "logs should fit using handling units");
    require(generic.used_capacity() == 14, "logs should use two handling units each");
    require(generic.free_capacity() == 6, "free capacity should subtract weighted stock");
    require(!generic.add_stock(Product::Boards, 4), "capacity overflow should be rejected");
    require(!generic.add_stock(Product::Milk, 1), "generic storage should reject liquid products");
    require(!generic.add_stock(Product::Logs, -1), "negative stock additions should be rejected");
    require(!generic.remove_stock(Product::Logs, 8), "removing more than stock should fail atomically");
    require(generic.stock(Product::Logs) == 7, "failed removal must not change stock");

    Inventory valued(StorageType::Generic, 40);
    require(valued.add_stock(Product::Logs, 3, 30), "valued inventory should accept a total cost basis");
    require(valued.add_stock(Product::Logs, 2, 30), "additional lots should combine into weighted-average stock");
    require(valued.stock_value(Product::Logs) == 60 && valued.unit_cost(Product::Logs) == 12,
        "inventory should report total value and integer weighted-average unit cost");
    Money removal_value = 0;
    require(valued.cost_for_removal(Product::Logs, 2, removal_value) && removal_value == 24,
        "partial removal should use the current weighted-average unit cost");
    require(valued.remove_stock(Product::Logs, 2, &removal_value) && removal_value == 24,
        "removed product should return its carrying value");
    require(valued.stock(Product::Logs) == 3 && valued.stock_value(Product::Logs) == 36,
        "partial removal should preserve the remaining inventory value");
    require(valued.remove_stock(Product::Logs, 3, &removal_value) && removal_value == 36,
        "final removal should take any integer-rounding remainder");
    require(valued.stock_value(Product::Logs) == 0 && valued.unit_cost(Product::Logs) == 0,
        "empty inventory should have zero carrying value and unit cost");

    Inventory liquid(StorageType::Liquid, 6);
    require(liquid.add_stock(Product::Milk, 3), "liquid storage should accept milk");
    require(!liquid.add_stock(Product::FrozenFish, 1), "liquid storage should reject frozen products");
    Inventory freezer(StorageType::Freezer, 4);
    require(freezer.add_stock(Product::FrozenFish, 2), "freezer should accept frozen fish");

    require(generic.reserve_capacity(4), "free capacity should be reservable");
    require(generic.reserved_capacity() == 4 && generic.free_capacity() == 2, "reservation should reduce free capacity");
    require(!generic.reserve_capacity(3), "reservation must not exceed free capacity");
    require(generic.release_capacity(4), "a valid reservation should release");
    require(!generic.release_capacity(1), "releasing more than reserved capacity should fail");
}

void test_factory_cell_budget_and_connections()
{
    BasicNetwork n;
    for (int i = 0; i < kMaxFactoryCells; ++i)
        n.simulation.add_inventory_cell(n.factory, "Storage", StorageType::Generic, 10);
    require(n.simulation.factory(n.factory).used_cells == kMaxFactoryCells, "each initial module should consume one cell");
    require_throws([&] { n.simulation.add_inventory_cell(n.factory, "Overflow", StorageType::Generic, 10); },
        "factory must reject modules beyond its cell budget");
    require_throws([&] { n.simulation.create_factory("Too large", n.company, kMaxFactoryCells + 1); },
        "factory capacity must be capped at 20 cells");
    require_throws([&] { n.simulation.create_factory("Zero", n.company, 0); },
        "zero-cell factories must be rejected");

    BasicNetwork sales_network;
    auto one = sales_network.simulation.add_inventory_cell(sales_network.factory, "One", StorageType::Generic, 10);
    auto two = sales_network.simulation.add_inventory_cell(sales_network.factory, "Two", StorageType::Generic, 10);
    auto three = sales_network.simulation.add_inventory_cell(sales_network.factory, "Three", StorageType::Generic, 10);
    auto sale = sales_network.simulation.add_sales_cell(sales_network.factory, "Outlet", SaleChannel::B2C,
        {one, two}, {{Product::Chairs, {10}}}, 5);
    require(sales_network.simulation.module(sale).connected_inventories.size() == 2,
        "sales cell should accept the planned maximum of two inventory connections");
    require_throws([&] { sales_network.simulation.add_sales_cell(sales_network.factory, "Too many", SaleChannel::B2C,
        {one, two, three}, {{Product::Chairs, {10}}}, 5); },
        "sales cell must reject more than two inventory connections");
    require_throws([&] { sales_network.simulation.add_sales_cell(sales_network.factory, "No throughput", SaleChannel::B2C,
        {one}, {{Product::Chairs, {10}}}, 0); }, "sales cell must require positive throughput");
}

void test_rejected_module_configuration_is_transactional()
{
    BasicNetwork n;
    const auto one=n.simulation.add_inventory_cell(n.factory,"One",StorageType::Generic,20);
    const auto two=n.simulation.add_inventory_cell(n.factory,"Two",StorageType::Generic,20);
    const auto three=n.simulation.add_inventory_cell(n.factory,"Three",StorageType::Generic,20);
    const auto initial_module_count=n.simulation.modules().size();
    const auto initial_cells=n.simulation.factory(n.factory).used_cells;
    auto unchanged=[&](const std::string& operation){
        require(n.simulation.modules().size()==initial_module_count,operation+" must not leave an orphan module");
        require(n.simulation.factory(n.factory).used_cells==initial_cells,operation+" must not consume a factory cell");
    };

    require_throws([&]{n.simulation.add_inventory_cell(n.factory,"Invalid storage",StorageType::Generic,0);},
        "invalid inventory capacity should be rejected");
    unchanged("invalid inventory creation");
    require_throws([&]{n.simulation.add_market_input_cell(n.factory,"Wrong storage",one,Product::Milk,1,1,1,1);},
        "market input incompatible with storage should be rejected");
    unchanged("invalid market-input creation");
    require_throws([&]{n.simulation.add_manufacturing_cell(n.factory,"Unknown recipe",999,{one},{two});},
        "manufacturing with an unknown recipe should be rejected");
    unchanged("invalid manufacturing creation");
    require_throws([&]{n.simulation.add_manufacturing_cell(n.factory,"Duplicate input",999,{one,one},{two});},
        "duplicate inventory connections should be rejected");
    unchanged("duplicate manufacturing connection");
    require_throws([&]{n.simulation.add_sales_cell(n.factory,"Too many",SaleChannel::B2C,
        {one,two,three},{{Product::Chairs,{10}}},5);},
        "sales cell above its connection limit should be rejected");
    unchanged("invalid sales creation");

    const auto other=n.simulation.create_factory("Other",n.company,4);
    const auto destination=n.simulation.add_inventory_cell(other,"Destination",StorageType::Generic,20);
    const auto after_setup_count=n.simulation.modules().size();
    const auto after_setup_cells=n.simulation.factory(n.factory).used_cells;
    require_throws([&]{n.simulation.add_internal_transfer_cell(n.factory,"Invalid transfer",
        {{one},destination,{{Product::Milk,1}},5,1});},
        "transfer into incompatible storage should be rejected");
    require(n.simulation.modules().size()==after_setup_count,"invalid transfer must not leave an orphan module");
    require(n.simulation.factory(n.factory).used_cells==after_setup_cells,"invalid transfer must not consume a cell");
}

void test_market_purchase_delivery_and_cash_accounting()
{
    BasicNetwork n(100);
    auto stock = n.simulation.add_inventory_cell(n.factory, "Stock", StorageType::Generic, 20);
    n.simulation.add_market_input_cell(n.factory, "Buy cotton", stock, Product::Cotton, 2, 2, 4, 2, 3);

    n.simulation.step();
    require(n.simulation.inventory(stock).stock(Product::Cotton) == 0, "purchased goods must not arrive immediately");
    require(n.simulation.shipments().size() == 1, "market order should create a shipment");
    require(n.simulation.company(n.company).cash == 86, "goods and delivery cost should be charged at dispatch");
    require(n.simulation.company(n.company).operating_expenses == 14, "goods and delivery should be recorded as expenses");
    require(n.simulation.stats().market_transport_costs == 6, "market transport stats should use handling units");
    require(n.simulation.summary().find("transport(market/internal)=$0.06/$0.00") != std::string::npos,
        "summary should expose separate market and internal transport costs");

    n.simulation.step();
    require(n.simulation.inventory(stock).stock(Product::Cotton) == 0, "delivery delay should be respected");
    n.simulation.step();
    require(n.simulation.inventory(stock).stock(Product::Cotton) == 2, "shipment should arrive on its scheduled tick");
    require(n.simulation.shipments().empty(), "arrived shipments should be removed");
    require(n.simulation.stats().units_purchased == 2, "purchase stats should count arrived quantities");
    require(n.simulation.inventory(stock).stock_value(Product::Cotton) == 14 &&
        n.simulation.inventory(stock).unit_cost(Product::Cotton) == 7,
        "received market stock should capitalize goods price and freight into product cost");
}

void test_failed_delivery_keeps_stock_and_counters_consistent()
{
    constexpr auto quantity = std::numeric_limits<Quantity>::max() / 100 + 1;
    BasicNetwork network;
    auto& simulation = network.simulation;
    const auto storage = simulation.add_inventory_cell(network.factory, "Stock", StorageType::Generic, 2 * quantity);
    simulation.add_market_input_cell(network.factory, "Buy cotton", storage, Product::Cotton, quantity, quantity, 0, 1);
    simulation.step();
    const auto reserved = simulation.inventory(storage).reserved_capacity();
    simulation.step();

    require(simulation.shipments().size() == 1, "unrecorded shipment must remain pending");
    require(simulation.inventory(storage).reserved_capacity() == reserved, "failed arrival retains its reservation");
    require(simulation.inventory(storage).stock(Product::Cotton) == 0 && simulation.stats().units_purchased == 0,
        "failed arrival must not create stock or count as purchased");
    std::stringstream save;
    simulation.save(save);
    auto restored = Simulation::load(save);
    require(restored.state_hash() == simulation.state_hash(), "an overdue shipment survives save and load");
    restored.step();
    simulation.step();
    require(restored.state_hash() == simulation.state_hash(), "pending shipments retry deterministically");
}

void test_failed_batch_completion_preserves_all_outputs()
{
    constexpr auto quantity = 2 * (std::numeric_limits<Quantity>::max() / 100 + 1);
    BasicNetwork network;
    auto& simulation = network.simulation;
    const auto input = simulation.add_inventory_cell(network.factory, "Inputs", StorageType::Generic, 10);
    const auto output = simulation.add_inventory_cell(network.factory, "Outputs", StorageType::Generic, 2 * quantity + 2);
    const auto order = simulation.add_market_input_cell(network.factory, "Buy cotton", input, Product::Cotton, 1, 1, 0, 1);
    const auto recipe = simulation.create_recipe("Split", {{Product::Cotton, 1}},
        {{Product::Boards, 1}, {Product::Textile, quantity}}, 1, 1);
    const auto line = simulation.add_manufacturing_cell(network.factory, "Line", recipe, {input}, {output});

    simulation.step();
    require(simulation.set_module_enabled(order, false), "stop the input after dispatch");
    simulation.step();
    const auto reserved = simulation.inventory(output).reserved_capacity();
    simulation.step();

    require(simulation.module(line).active_batch.has_value() && simulation.module(line).block_reason == BlockReason::CostOverflow,
        "failed completion retains the batch and reports the problem");
    require(simulation.inventory(output).stock(Product::Boards) == 0 &&
        simulation.inventory(output).stock(Product::Textile) == 0 &&
        simulation.inventory(output).reserved_capacity() == reserved,
        "one failed output leaves all stock and reservations untouched");
    require(simulation.stats().units_produced == 0 &&
        simulation.company(network.company).operating_expenses == 1 &&
        simulation.company(network.company).labor_experience_batches == 0,
        "failure neither counts production and experience nor charges the batch twice");
    std::stringstream save;
    simulation.save(save);
    auto restored = Simulation::load(save);
    restored.step();
    simulation.step();
    require(restored.state_hash() == simulation.state_hash(), "saving mid-retry preserves batch continuation");
}

void test_offered_price_status_respects_actual_sales()
{
    auto simulation = Simulation::make_furniture_scenario();
    const auto sale = std::find_if(simulation.modules().begin(), simulation.modules().end(),
        [](const auto& entry) { return entry.second.type == ModuleType::B2CSale; })->first;
    simulation.run(14);
    const auto sold = simulation.stats().units_sold_b2c;
    simulation.step();
    require(simulation.stats().units_sold_b2c > sold, "the store sells a chair on tick 15");
    require(simulation.module(sale).block_reason != BlockReason::NoDemand,
        "an empty demographic segment cannot overwrite a successful sale");
}

void test_terminal_actions_share_the_core_guard()
{
    auto simulation = Simulation::make_furniture_scenario();
    const auto sale = std::find_if(simulation.modules().begin(), simulation.modules().end(),
        [](const auto& entry) { return entry.second.type == ModuleType::B2CSale; })->first;
    const auto production = std::find_if(simulation.modules().begin(), simulation.modules().end(),
        [](const auto& entry) { return entry.second.type == ModuleType::Manufacturing; })->first;
    const auto unaffordable = static_cast<std::uint64_t>(simulation.company(1).cash / kLaborTrainingCostPerSkillPoint) + 1;
    require(!simulation.train_labor(1, unaffordable) && simulation.outcome() == GameOutcome::Lost,
        "unaffordable training ends the operating session");
    const auto terminal_hash = simulation.state_hash();
    require(!simulation.set_sale_price(sale, Product::Chairs, 121) &&
        !simulation.set_module_enabled(sale, false) &&
        !simulation.set_manufacturing_recipe(production, simulation.recipes().begin()->first),
        "direct callers cannot modify prices, modules, or recipes after loss");
    require(simulation.state_hash() == terminal_hash, "rejected terminal actions do not change state");
}


void test_quality_from_materials_labor_and_training()
{
    auto produce = [](Product raw_product, Product finished_product, Quality material_quality, Quality trained_points) {
        BasicNetwork n(100000);
        const auto input=n.simulation.add_inventory_cell(n.factory,"Input",StorageType::Generic,20);
        const auto output=n.simulation.add_inventory_cell(n.factory,"Output",StorageType::Generic,20);
        const auto recipe=n.simulation.create_recipe("Finished product",{{raw_product,1}},{{finished_product,1}},1,0);
        n.simulation.add_market_input_cell(n.factory,"Buy material",input,raw_product,1,1,0,1,0,material_quality);
        n.simulation.add_manufacturing_cell(n.factory,"Mill",recipe,{input},{output});
        if(trained_points)require(n.simulation.train_labor(n.company,trained_points),"affordable labor training should succeed");
        n.simulation.run(3);
        return std::make_pair(n.simulation.inventory(output).quality(finished_product),n.simulation.company(n.company).labor_skill);
    };
    const auto baseline=produce(Product::Logs,Product::Boards,80,0);
    require(baseline.first==74&&baseline.second==50,
        "output quality should weight material 80% and default labor skill 20%");
    const auto trained=produce(Product::Logs,Product::Boards,80,25);
    require(trained.first==79&&trained.second==75,
        "paid training should raise labor contribution while material remains dominant");
    const auto higher_material=produce(Product::Logs,Product::Boards,90,0);
    require(higher_material.first==82,
        "higher material quality should improve output more than an equivalent labor change");
    const auto cotton_quality=produce(Product::Cotton,Product::Textile,85,0);
    require(cotton_quality.first==78,
        "cotton quality should flow through textile production using the same material-dominant formula");
    BasicNetwork uncapped(100000);
    require(uncapped.simulation.train_labor(uncapped.company,100)&&
        uncapped.simulation.company(uncapped.company).labor_skill==150,
        "labor skill should be trainable above 100 without an arbitrary skill cap");
    std::stringstream high_skill_save;
    uncapped.simulation.save(high_skill_save);
    const auto restored_high_skill=Simulation::load(high_skill_save);
    require(restored_high_skill.company(uncapped.company).labor_skill==150,
        "save/load should preserve labor skill values above the product-quality range");

    Inventory blended(StorageType::Generic,10);
    require(blended.add_stock(Product::Cotton,2,0,80)&&blended.add_stock(Product::Cotton,1,0,90),
        "inventory should accept quality-tagged lots");
    require(blended.quality(Product::Cotton)==83,
        "mixed inventory quality should be quantity-weighted and rounded to nearest whole point");
    require(blended.remove_stock(Product::Cotton,3)&&blended.quality(Product::Cotton)==kDefaultProductQuality,
        "empty inventory should return to the default quality value");

    auto progression=BasicNetwork(1000);
    const auto raw=progression.simulation.add_inventory_cell(progression.factory,"Logs",StorageType::Generic,2);
    const auto boards=progression.simulation.add_inventory_cell(progression.factory,"Boards",StorageType::Generic,3000);
    const auto recipe=progression.simulation.create_recipe("One board",{{Product::Logs,1}},{{Product::Boards,1}},1,0);
    progression.simulation.add_market_input_cell(progression.factory,"Buy logs",raw,Product::Logs,1,1,0,1,0,90);
    progression.simulation.add_manufacturing_cell(progression.factory,"Mill",recipe,{raw},{boards});
    progression.simulation.run(2003);
    require(progression.simulation.company(progression.company).labor_experience_batches>=kLaborBatchesPerSkillPoint&&
        progression.simulation.company(progression.company).labor_skill==51,
        "company labor skill should gain one point after every 1,000 completed production batches (completed="+
            std::to_string(progression.simulation.company(progression.company).labor_experience_batches)+", skill="+
            std::to_string(progression.simulation.company(progression.company).labor_skill)+")");
    BasicNetwork idle;
    idle.simulation.run(5000);
    require(idle.simulation.company(idle.company).labor_skill==50&&
        idle.simulation.company(idle.company).labor_experience_batches==0,
        "time without completed production must not increase labor skill or experience");

    auto scenario=Simulation::make_three_factory_scenario();
    Quality logs=0,cotton=0;
    for(const auto& module:scenario.modules())if(module.second.market_input){
        if(module.second.market_input->product==Product::Logs)logs=module.second.market_input->quality;
        if(module.second.market_input->product==Product::Cotton)cotton=module.second.market_input->quality;
    }
    require(logs==90&&cotton==85,"prototype should use one configured timber grade and one cotton grade");
    scenario.step();
    bool saw_timber_delivery=false,saw_cotton_delivery=false;
    for(const auto& shipment:scenario.shipments()){
        if(shipment.second.product==Product::Logs&&shipment.second.quality==90)saw_timber_delivery=true;
        if(shipment.second.product==Product::Cotton&&shipment.second.quality==85)saw_cotton_delivery=true;
    }
    require(saw_timber_delivery&&saw_cotton_delivery,
        "market shipment observations should preserve the configured timber and cotton grades");

    BasicNetwork unaffordable(499);
    require(!unaffordable.simulation.train_labor(unaffordable.company,1)&&
        unaffordable.simulation.outcome()==GameOutcome::Lost,
        "attempting unaffordable paid training should trigger the immediate loss condition");
}

void test_market_input_targets_pending_orders_and_block_reasons()
{
    BasicNetwork pending;
    const auto stock=pending.simulation.add_inventory_cell(pending.factory,"Stock",StorageType::Generic,4);
    const auto buyer=pending.simulation.add_market_input_cell(pending.factory,"Buy cotton",stock,Product::Cotton,4,4,0,3);
    pending.simulation.step();
    require(pending.simulation.shipments().size()==1,"market input should dispatch one order toward its target");
    require(pending.simulation.inventory(stock).reserved_capacity()==4,"inbound goods should reserve destination capacity");
    pending.simulation.step();
    require(pending.simulation.shipments().size()==1,"pending order should count toward target and prevent duplicate buying");
    require(pending.simulation.module(buyer).block_reason==BlockReason::WaitingForDelivery,
        "buyer should report that it is waiting for its pending delivery");
    pending.simulation.run(2);
    require(pending.simulation.inventory(stock).stock(Product::Cotton)==4,"shipment should fill the configured target exactly");
    require(pending.simulation.inventory(stock).free_capacity()==0,"arrived stock should consume the reserved space");
    require(pending.simulation.module(buyer).block_reason==BlockReason::TargetStockReached,
        "buyer should report when on-hand stock satisfies the target");

    BasicNetwork poor(5);
    const auto poor_stock=poor.simulation.add_inventory_cell(poor.factory,"Stock",StorageType::Generic,10);
    const auto unaffordable=poor.simulation.add_market_input_cell(poor.factory,"Buy cotton",poor_stock,Product::Cotton,2,2,4,1);
    poor.simulation.step();
    require(poor.simulation.module(unaffordable).block_reason==BlockReason::InsufficientCash,
        "market input should identify inability to pay for goods");
    require(poor.simulation.outcome()==GameOutcome::Lost&&poor.simulation.outcome_company()==poor.company,
        "attempting an unaffordable market purchase should immediately lose the game");
    require(poor.simulation.shipments().empty()&&poor.simulation.inventory(poor_stock).reserved_capacity()==0,
        "unaffordable purchases must create neither shipments nor reservations");
    require(poor.simulation.company(poor.company).cash==5,"failed purchase should not change cash");
    const auto loss_tick=poor.simulation.tick();
    poor.simulation.run(100);
    require(poor.simulation.tick()==loss_tick,"a lost game must not advance further ticks");

    BasicNetwork full;
    const auto mixed=full.simulation.add_inventory_cell(full.factory,"Mixed storage",StorageType::Generic,2);
    full.simulation.add_market_input_cell(full.factory,"Buy cotton",mixed,Product::Cotton,2,2,0,1);
    const auto blocked=full.simulation.add_market_input_cell(full.factory,"Buy logs",mixed,Product::Logs,1,1,0,1);
    full.simulation.step();
    require(full.simulation.module(blocked).block_reason==BlockReason::DestinationStorageFull,
        "market input should report incompatible available capacity when storage is reserved");
    full.simulation.step();
    require(full.simulation.inventory(mixed).stock(Product::Cotton)==2,
        "the first order should arrive and fill the compatible storage");
    require(full.simulation.module(blocked).block_reason==BlockReason::DestinationStorageFull,
        "market input should remain blocked while mixed storage has no free capacity");
}

void test_manufacturing_inputs_outputs_and_block_reasons()
{
    BasicNetwork n;
    const auto recipe = n.simulation.create_recipe("Make boards", {{Product::Logs, 1}}, {{Product::Boards, 2}}, 2, 7);
    const auto logs = n.simulation.add_inventory_cell(n.factory, "Logs", StorageType::Generic, 20);
    const auto boards = n.simulation.add_inventory_cell(n.factory, "Boards", StorageType::Generic, 20);
    n.simulation.add_market_input_cell(n.factory, "Buy logs", logs, Product::Logs, 1, 1, 0, 1);
    const auto line = n.simulation.add_manufacturing_cell(n.factory, "Saw", recipe, {logs}, {boards});

    n.simulation.step();
    require(n.simulation.module(line).block_reason == BlockReason::MissingInput,
        "manufacturing should report missing inputs while a purchase is in transit");
    n.simulation.run(1);
    require(n.simulation.module(line).active_batch.has_value(), "manufacturing should start once inputs arrive");
    require(n.simulation.inventory(logs).stock(Product::Logs) == 0, "recipe inputs should be consumed when batch starts");
    require(n.simulation.inventory(boards).stock(Product::Boards) == 0, "outputs should wait for batch completion");
    require(n.simulation.company(n.company).cash == 993, "processing cost should be charged once at batch start");
    require(n.simulation.company(n.company).operating_expenses == 7, "processing cost should be recorded at batch start");

    n.simulation.step();
    require(n.simulation.inventory(boards).stock(Product::Boards) == 0, "batch must not finish before its duration");
    n.simulation.step();
    require(n.simulation.inventory(boards).stock(Product::Boards) == 2, "completed batch should add all outputs");
    require(n.simulation.stats().units_produced == 2, "production stats should count output units");
    require(n.simulation.inventory(boards).stock_value(Product::Boards) == 7 &&
        n.simulation.inventory(boards).unit_cost(Product::Boards) == 3,
        "finished output should carry input value plus recipe processing cost");
}

void test_cost_basis_flows_through_multi_output_production()
{
    BasicNetwork n;
    const auto recipe=n.simulation.create_recipe("Split output",{{Product::Logs,1},{Product::Cotton,1}},
        {{Product::Boards,2},{Product::Beams,1}},1,2);
    const auto inputs=n.simulation.add_inventory_cell(n.factory,"Inputs",StorageType::Generic,30);
    const auto outputs=n.simulation.add_inventory_cell(n.factory,"Outputs",StorageType::Generic,40);
    n.simulation.add_market_input_cell(n.factory,"Buy logs",inputs,Product::Logs,1,1,2,1);
    n.simulation.add_market_input_cell(n.factory,"Buy cotton",inputs,Product::Cotton,1,1,3,1);
    n.simulation.add_manufacturing_cell(n.factory,"Split line",recipe,{inputs},{outputs});

    n.simulation.run(3);
    const auto& inventory=n.simulation.inventory(outputs);
    require(inventory.stock(Product::Boards)==2&&inventory.stock(Product::Beams)==1,
        "completed multi-output recipe should create every configured output");
    require(inventory.stock_value(Product::Boards)+inventory.stock_value(Product::Beams)==7,
        "output valuation should preserve both input costs plus processing cost exactly");
    require(inventory.stock_value(Product::Boards)==4&&inventory.stock_value(Product::Beams)==3,
        "integer cost remainder should go to the final product in deterministic map order");
}

void test_manufacturing_recipe_can_change_only_between_batches()
{
    BasicNetwork n;
    const auto boards_recipe=n.simulation.create_recipe("Saw boards",{{Product::Logs,1}},{{Product::Boards,1}},2,0);
    const auto textile_recipe=n.simulation.create_recipe("Weave textile",{{Product::Cotton,1}},{{Product::Textile,1}},1,0);
    const auto input=n.simulation.add_inventory_cell(n.factory,"Raw stock",StorageType::Generic,30);
    const auto output=n.simulation.add_inventory_cell(n.factory,"Finished stock",StorageType::Generic,30);
    n.simulation.add_market_input_cell(n.factory,"Buy logs",input,Product::Logs,1,1,0,1);
    n.simulation.add_market_input_cell(n.factory,"Buy cotton",input,Product::Cotton,1,1,0,1);
    const auto line=n.simulation.add_manufacturing_cell(n.factory,"Flexible line",boards_recipe,{input},{output});

    require(!n.simulation.set_manufacturing_recipe(line,999),"unknown recipe IDs should be rejected");
    const auto wrong_type=n.simulation.add_inventory_cell(n.factory,"Not production",StorageType::Generic,10);
    require(!n.simulation.set_manufacturing_recipe(wrong_type,textile_recipe),"non-manufacturing modules should reject recipe changes");
    require(n.simulation.set_manufacturing_recipe(line,textile_recipe),"valid recipe should be selectable before production");
    require(n.simulation.module(line).recipe_id==textile_recipe,"selected recipe should be stored on the manufacturing cell");

    n.simulation.run(2);
    require(n.simulation.module(line).active_batch.has_value(),"selected textile recipe should start once its input arrives");
    require(n.simulation.module(line).active_batch->recipe_id==textile_recipe,"active batch should use the selected recipe");
    const auto active_hash=n.simulation.state_hash();
    require(!n.simulation.set_manufacturing_recipe(line,boards_recipe),"active batches must not be interrupted by recipe changes");
    require(n.simulation.state_hash()==active_hash,"rejected recipe change must leave simulation state unchanged");

    n.simulation.step();
    require(n.simulation.inventory(output).stock(Product::Textile)==1,"selected recipe should produce textile on completion");
    require(n.simulation.set_manufacturing_recipe(line,boards_recipe),"recipe should be changeable after the active batch completes");
    n.simulation.step();
    require(n.simulation.module(line).active_batch&&n.simulation.module(line).active_batch->recipe_id==boards_recipe,
        "subsequent production should use the newly selected recipe");
}

void test_multi_input_recipe_is_atomic_when_input_missing()
{
    BasicNetwork n;
    auto recipe = n.simulation.create_recipe("Assemble", {{Product::Beams, 1}, {Product::Textile, 2}},
        {{Product::Chairs, 1}}, 1, 0);
    auto inputs = n.simulation.add_inventory_cell(n.factory, "Inputs", StorageType::Generic, 40);
    auto output = n.simulation.add_inventory_cell(n.factory, "Output", StorageType::Generic, 20);
    auto line = n.simulation.add_manufacturing_cell(n.factory, "Assembly", recipe, {inputs}, {output});
    n.simulation.step();
    require(n.simulation.module(line).block_reason == BlockReason::MissingInput,
        "multi-input recipe should block if any ingredient is missing");
    require(n.simulation.inventory(inputs).physical_quantity() == 0,
        "failed recipe start must not partially consume available ingredients");
}

void test_output_capacity_blocks_without_consuming_inputs()
{
    BasicNetwork n;
    const auto recipe = n.simulation.create_recipe("Build chair", {{Product::Logs, 1}}, {{Product::Chairs, 1}}, 1, 0);
    const auto inputs = n.simulation.add_inventory_cell(n.factory, "Inputs", StorageType::Generic, 20);
    const auto cramped_output = n.simulation.add_inventory_cell(n.factory, "Cramped output", StorageType::Generic, 4);
    n.simulation.add_market_input_cell(n.factory, "Buy logs", inputs, Product::Logs, 1, 1, 0, 1);
    const auto line = n.simulation.add_manufacturing_cell(n.factory, "Assembly", recipe, {inputs}, {cramped_output});

    n.simulation.run(2);
    require(n.simulation.module(line).block_reason == BlockReason::OutputStorageFull,
        "recipe should report when its output cannot fit");
    require(n.simulation.inventory(inputs).stock(Product::Logs) == 1,
        "failed output-capacity planning must leave all inputs untouched");
    require(!n.simulation.module(line).active_batch, "blocked production must not create an active batch");
}

void test_concurrent_production_reserves_shared_output_capacity()
{
    BasicNetwork n;
    const auto recipe=n.simulation.create_recipe("Make boards",{{Product::Logs,1}},{{Product::Boards,1}},2,0);
    const auto inputs=n.simulation.add_inventory_cell(n.factory,"Shared input",StorageType::Generic,20);
    const auto output=n.simulation.add_inventory_cell(n.factory,"Shared output",StorageType::Generic,2);
    n.simulation.add_market_input_cell(n.factory,"Buy logs",inputs,Product::Logs,2,2,0,1);
    const auto first=n.simulation.add_manufacturing_cell(n.factory,"Line one",recipe,{inputs},{output});
    const auto second=n.simulation.add_manufacturing_cell(n.factory,"Line two",recipe,{inputs},{output});

    n.simulation.run(2);
    require(n.simulation.module(first).active_batch.has_value(),"first line should reserve the only output capacity");
    require(!n.simulation.module(second).active_batch&&n.simulation.module(second).block_reason==BlockReason::OutputStorageFull,
        "second line should block when the first line reserves shared output space");
    require(n.simulation.inventory(output).reserved_capacity()==2,
        "output capacity should be reserved exactly once for the active batch");
    require(n.simulation.inventory(inputs).stock(Product::Logs)==1,
        "blocked second line should not consume its input");
    n.simulation.run(2);
    require(n.simulation.inventory(output).stock(Product::Boards)==1,
        "completed production should fill the shared output inventory without overbooking");
    require(n.simulation.inventory(output).used_capacity()<=n.simulation.inventory(output).capacity(),
        "completed batches must preserve the output inventory capacity invariant");
}

void test_simultaneous_lines_cannot_overspend_company_cash()
{
    BasicNetwork n(5);
    const auto recipe=n.simulation.create_recipe("Paid batch",{{Product::Logs,1}},{{Product::Boards,1}},3,5);
    const auto first_input=n.simulation.add_inventory_cell(n.factory,"Input one",StorageType::Generic,10);
    const auto second_input=n.simulation.add_inventory_cell(n.factory,"Input two",StorageType::Generic,10);
    const auto first_output=n.simulation.add_inventory_cell(n.factory,"Output one",StorageType::Generic,10);
    const auto second_output=n.simulation.add_inventory_cell(n.factory,"Output two",StorageType::Generic,10);
    n.simulation.add_market_input_cell(n.factory,"Buy one",first_input,Product::Logs,1,1,0,1);
    n.simulation.add_market_input_cell(n.factory,"Buy two",second_input,Product::Logs,1,1,0,1);
    const auto first=n.simulation.add_manufacturing_cell(n.factory,"Line one",recipe,{first_input},{first_output});
    const auto second=n.simulation.add_manufacturing_cell(n.factory,"Line two",recipe,{second_input},{second_output});

    n.simulation.run(2);
    require(n.simulation.module(first).active_batch.has_value(),"first affordable batch should start");
    require(!n.simulation.module(second).active_batch&&n.simulation.module(second).block_reason==BlockReason::InsufficientCash,
        "later batch should see cash reserved by the first batch");
    require(n.simulation.outcome()==GameOutcome::Lost,
        "an unaffordable second production batch should trigger defeat");
    require(n.simulation.company(n.company).cash==0&&n.simulation.company(n.company).operating_expenses==5,
        "simultaneous starts must not spend more than available company cash");
    require(n.simulation.inventory(second_input).stock(Product::Logs)==1,
        "line blocked by company cash must retain its input inventory");
}

void test_internal_transfer_and_shared_market_demand()
{
    BasicNetwork n;
    auto receiving_factory = n.simulation.create_factory("Receiver", n.company, 8);
    auto source = n.simulation.add_inventory_cell(n.factory, "Source", StorageType::Generic, 30);
    auto destination = n.simulation.add_inventory_cell(receiving_factory, "Destination", StorageType::Generic, 30);
    n.simulation.add_market_input_cell(n.factory, "Buy beams", source, Product::Beams, 2, 2, 1, 1);
    const auto transfer = n.simulation.add_internal_transfer_cell(n.factory, "Transfer", {{source}, destination, {{Product::Beams, 2}}, 6, 2, 2});

    n.simulation.step();
    require(n.simulation.module(transfer).block_reason == BlockReason::MissingStock,
        "transfer should report missing source stock while market goods are in transit");
    n.simulation.step();
    require(n.simulation.company(n.company).cash == 986,
        "market and internal delivery charges should be paid when dispatched");
    require(n.simulation.company(n.company).operating_expenses == 14,
        "market purchase and internal delivery fees should be accounted as expenses");
    require(n.simulation.stats().market_transport_costs == 0 && n.simulation.stats().internal_transport_costs == 12,
        "internal transfer fees should use the product's handling units");
    n.simulation.step();
    require(n.simulation.inventory(source).stock(Product::Beams) == 0, "transfer should remove dispatched goods from source stock");
    require(n.simulation.inventory(destination).stock(Product::Beams) == 0, "transferred goods should respect delivery time");
    n.simulation.step();
    require(n.simulation.inventory(destination).stock(Product::Beams) == 2, "internal shipment should arrive at destination");
    require(n.simulation.stats().units_transferred == 2, "transfer stats should count delivered goods");
    require(n.simulation.company(n.company).revenue == 0, "internal transfers must not create company revenue");
    require(n.simulation.inventory(destination).stock_value(Product::Beams) == 14 &&
        n.simulation.inventory(destination).unit_cost(Product::Beams) == 7,
        "internal transfers should preserve source value and capitalize delivery fees");
    require(n.simulation.module(transfer).block_reason == BlockReason::TargetStockReached,
        "transfer should explain when its destination target has been satisfied");

    BasicNetwork sales;
    auto inv = sales.simulation.add_inventory_cell(sales.factory, "Stock", StorageType::Generic, 30);
    sales.simulation.add_market_input_cell(sales.factory, "Buy chairs", inv, Product::Chairs, 4, 4, 10, 1);
    sales.simulation.add_sales_cell(sales.factory, "Retail", SaleChannel::B2C, {inv}, {{Product::Chairs, {25}}}, 10);
    sales.simulation.set_market_demand({SaleChannel::B2C, Product::Chairs, 2, 25});
    sales.simulation.run(3);
    require(sales.simulation.stats().units_sold_b2c == 4, "sales should be capped by two units of demand per tick after delivery");
    require(sales.simulation.stats().unfilled_market_demand == 2,
        "regional integer demand should remain fully countable when divided across demographic segments");
    require(sales.simulation.company(sales.company).revenue == 100, "sales revenue should match sold units and offer price");
    require(sales.simulation.company(sales.company).cost_of_goods_sold == 40,
        "external sales should record carrying value as COGS without removing expenses twice");
    Money remaining_product_value=sales.simulation.inventory(inv).stock_value(Product::Chairs);
    for(const auto& shipment:sales.simulation.shipments())remaining_product_value+=shipment.second.total_cost;
    require(sales.simulation.company(sales.company).operating_expenses ==
        sales.simulation.company(sales.company).cost_of_goods_sold+remaining_product_value,
        "purchase expenses should reconcile to sold-goods cost plus remaining and in-transit product value");
}

void test_internal_transfer_destination_and_cash_diagnostics()
{
    BasicNetwork n;
    const auto receiver=n.simulation.create_factory("Receiver",n.company,6);
    const auto source=n.simulation.add_inventory_cell(n.factory,"Source",StorageType::Generic,30);
    const auto cramped=n.simulation.add_inventory_cell(receiver,"Cramped",StorageType::Generic,4);
    n.simulation.add_market_input_cell(n.factory,"Buy beams",source,Product::Beams,2,2,0,1);
    const auto transfer=n.simulation.add_internal_transfer_cell(n.factory,"Transfer",
        {{source},cramped,{{Product::Beams,2}},6,1,0});
    n.simulation.run(3);
    require(n.simulation.inventory(cramped).stock(Product::Beams)==1,
        "transfer should move only the amount that fits at its destination");
    require(n.simulation.module(transfer).block_reason==BlockReason::DestinationStorageFull,
        "transfer should identify destination capacity as the remaining blocker");

    BasicNetwork poor(1);
    const auto poor_receiver=poor.simulation.create_factory("Receiver",poor.company,6);
    const auto poor_source=poor.simulation.add_inventory_cell(poor.factory,"Source",StorageType::Generic,30);
    const auto poor_destination=poor.simulation.add_inventory_cell(poor_receiver,"Destination",StorageType::Generic,30);
    poor.simulation.add_market_input_cell(poor.factory,"Buy beams",poor_source,Product::Beams,2,2,0,1);
    const auto unaffordable=poor.simulation.add_internal_transfer_cell(poor.factory,"Paid transfer",
        {{poor_source},poor_destination,{{Product::Beams,2}},6,1,1});
    poor.simulation.run(2);
    require(poor.simulation.module(unaffordable).block_reason==BlockReason::InsufficientCash,
        "transfer should report when its delivery fee cannot be paid");
    require(poor.simulation.outcome()==GameOutcome::Lost,
        "an unaffordable internal delivery should trigger defeat");
    require(poor.simulation.inventory(poor_source).stock(Product::Beams)==2,
        "unaffordable transfer must leave goods in source inventory");
}

void test_internal_transfer_throughput_rotates_across_products()
{
    BasicNetwork n;
    const auto receiver=n.simulation.create_factory("Receiver",n.company,6);
    const auto source=n.simulation.add_inventory_cell(n.factory,"Source",StorageType::Generic,40);
    const auto destination=n.simulation.add_inventory_cell(receiver,"Destination",StorageType::Generic,80);
    n.simulation.add_market_input_cell(n.factory,"Buy beams",source,Product::Beams,2,2,0,1);
    n.simulation.add_market_input_cell(n.factory,"Buy textile",source,Product::Textile,3,3,0,1);
    const auto transfer=n.simulation.add_internal_transfer_cell(n.factory,"Mixed transfer",
        {{source},destination,{{Product::Beams,2},{Product::Textile,3}},6,2});

    n.simulation.run(3);
    require(n.simulation.shipments().size()>=2,
        "transfer should dispatch the first product and then the rotated product on subsequent ticks");
    bool beams_in_flight=false,textile_in_flight=false;
    for(const auto& shipment:n.simulation.shipments()){
        if(!shipment.second.market_purchase&&shipment.second.product==Product::Beams)beams_in_flight=true;
        if(!shipment.second.market_purchase&&shipment.second.product==Product::Textile)textile_in_flight=true;
    }
    require(beams_in_flight&&textile_in_flight,
        "both product targets should receive transfers despite sharing one handling budget");
    n.simulation.run(2);
    require(n.simulation.inventory(destination).stock(Product::Beams)==2,
        "beam target should arrive in full");
    require(n.simulation.inventory(destination).stock(Product::Textile)==3,
        "textile target should receive its turn and arrive in full");
    require(n.simulation.stats().units_transferred==5,
        "transfer statistics should include both products once delivered");
    require(n.simulation.module(transfer).block_reason==BlockReason::TargetStockReached,
        "transfer should settle to target-reached status after all goods arrive");
}

void test_sales_outlets_share_inventory_and_demand()
{
    BasicNetwork n;
    const auto stock = n.simulation.add_inventory_cell(n.factory, "Shared stock", StorageType::Generic, 40);
    n.simulation.add_market_input_cell(n.factory, "Buy chairs", stock, Product::Chairs, 4, 4, 0, 1);
    const auto first_sale = n.simulation.add_sales_cell(n.factory, "Outlet one", SaleChannel::B2C,
        {stock}, {{Product::Chairs, {10}}}, 20);
    const auto second_sale = n.simulation.add_sales_cell(n.factory, "Outlet two", SaleChannel::B2C,
        {stock}, {{Product::Chairs, {20}}}, 20);
    n.simulation.set_market_demand({SaleChannel::B2C, Product::Chairs, 3, 10});

    n.simulation.run(3);
    require(n.simulation.stats().units_sold_b2c == 4,
        "two outlets must not sell the same shared inventory units twice");
    require(n.simulation.stats().unfilled_market_demand == 5,
        "demographic fractional demand should aggregate without losing total regional demand");
    require(n.simulation.inventory(stock).stock(Product::Chairs) == 0,
        "all available chairs should be removed exactly once");
    require(n.simulation.company(n.company).revenue == 40,
        "only the first outlet should fulfill the available stock in deterministic module order");
    require(n.simulation.module(first_sale).type == ModuleType::B2CSale &&
        n.simulation.module(second_sale).type == ModuleType::B2CSale,
        "both modules should remain configured as B2C outlets");
}

void test_demographic_price_quality_preferences()
{
    Simulation simulation;
    CompanyId high_quality_company=0,low_price_company=0;
    auto add_seller=[&](const std::string& company_name,const std::string& factory_name,
        Quality quality,Money price){
        const auto company=simulation.create_company(company_name,10000);
        const auto factory=simulation.create_factory(factory_name,company,3);
        const auto inventory=simulation.add_inventory_cell(factory,"Chair stock",StorageType::Generic,10000);
        simulation.add_market_input_cell(factory,"Buy chairs",inventory,Product::Chairs,100,100,0,1,0,quality);
        simulation.add_sales_cell(factory,"Outlet",SaleChannel::B2C,{inventory},{{Product::Chairs,{price}}},100);
        return company;
    };
    high_quality_company=add_seller("Quality Furniture","Quality Factory",90,110);
    low_price_company=add_seller("Value Furniture","Value Factory",60,100);
    simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,10,120,20,50,30});
    simulation.run(6);

    const auto& stats=simulation.stats();
    require(stats.units_sold_rich>0&&stats.units_sold_middle_class>0&&stats.units_sold_poor>0,
        "consumer sales should be tracked across all configured demographic groups");
    require(simulation.company(high_quality_company).units_sold==stats.units_sold_rich,
        "quality-sensitive rich consumers should select the higher-quality offer despite its higher price");
    require(simulation.company(low_price_company).units_sold==stats.units_sold_middle_class+stats.units_sold_poor,
        "middle-class and poor consumers should prefer the cheaper offer when its quality tradeoff is acceptable");

    BasicNetwork invalid;
    require_throws([&]{invalid.simulation.set_market_demand(
        {SaleChannel::B2C,Product::Chairs,1,120,40,40,10});},
        "regional demographic shares that do not total 100 percent should be rejected");
}

void test_equal_price_competitors_rotate_sales_priority()
{
    Simulation simulation;
    CompanyId companies[3]{};
    for(std::size_t i=0;i<3;++i){
        companies[i]=simulation.create_company("Firm "+std::to_string(i+1),1000);
        const auto factory=simulation.create_factory("Factory "+std::to_string(i+1),companies[i],3);
        const auto inventory=simulation.add_inventory_cell(factory,"Chair stock",StorageType::Generic,20);
        simulation.add_market_input_cell(factory,"Buy chairs",inventory,Product::Chairs,4,4,0,1);
        simulation.add_sales_cell(factory,"Outlet",SaleChannel::B2C,{inventory},{{Product::Chairs,{100}}},5);
    }
    simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,1,100});
    simulation.run(1003);
    Quantity minimum=std::numeric_limits<Quantity>::max(),maximum=0;
    for(const auto company:companies){
        minimum=std::min(minimum,simulation.company(company).units_sold);
        maximum=std::max(maximum,simulation.company(company).units_sold);
    }
    require(simulation.stats().units_sold_b2c==1002&&maximum-minimum<=1,
        "equal-price sellers should share demographic segment sales fairly over a rotation cycle (total="+
            std::to_string(simulation.stats().units_sold_b2c)+", min="+std::to_string(minimum)+", max="+
            std::to_string(maximum)+")");
}

void test_three_firm_recipe_competition_scenario_is_deterministic()
{
    auto first=Simulation::make_recipe_competition_scenario();
    auto replay=Simulation::make_recipe_competition_scenario();
    first.run(10000);
    replay.run(10000);
    require(first.tick()==10000&&first.outcome()==GameOutcome::InProgress,
        "three-firm recipe competition should run for all 10,000 ticks");
    require(first.companies().size()==3&&first.factories().size()==6,
        "competition scenario should contain three firms, each with a production factory and retail store");
    for(const auto& factory:first.factories()){
        bool manufactures=false,serves_consumers=false;
        for(const auto module_id:factory.second.modules){
            const auto& module=first.module(module_id);
            manufactures=manufactures||module.type==ModuleType::Manufacturing;
            serves_consumers=serves_consumers||module.type==ModuleType::B2CSale;
        }
        require(!(manufactures&&serves_consumers),
            "a production facility must supply a separate retail facility instead of selling directly to consumers");
    }
    require(first.state_hash()==replay.state_hash(),
        "three-firm competition should reproduce an identical 10,000-tick state hash");
    for(const auto& company:first.companies()){
        require(company.second.units_sold>0,
            "every competing firm should receive sales in the shared market");
        require(company.second.cash>=0,
            "no firm should have negative cash during the competition run");
    }
    require(first.stats().units_sold_b2c<=10000,
        "three firms must share one regional unit of chair demand per tick");
    require(first.company(3).units_sold>first.company(1).units_sold,
        "the express firm should sell more than the economy firm when its faster recipe can supply stock");
}

void test_sales_throughput_is_shared_across_products_and_inventories()
{
    BasicNetwork n;
    const auto boards=n.simulation.add_inventory_cell(n.factory,"Boards stock",StorageType::Generic,20);
    const auto chairs=n.simulation.add_inventory_cell(n.factory,"Chairs stock",StorageType::Generic,20);
    n.simulation.add_market_input_cell(n.factory,"Buy boards",boards,Product::Boards,3,3,0,1);
    n.simulation.add_market_input_cell(n.factory,"Buy chairs",chairs,Product::Chairs,2,2,0,1);
    const auto sale=n.simulation.add_sales_cell(n.factory,"Mixed outlet",SaleChannel::B2C,{boards,chairs},
        {{Product::Boards,{10}},{Product::Chairs,{20}}},10);
    n.simulation.set_market_demand({SaleChannel::B2C,Product::Boards,3,10});
    n.simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,2,20});

    n.simulation.run(2);
    require(n.simulation.stats().units_sold_b2c==3,
        "one outlet must share its handling throughput between all products in the same tick");
    require(n.simulation.inventory(boards).stock(Product::Boards)==0,
        "the first demanded product should consume its handling share");
    require(n.simulation.inventory(chairs).stock(Product::Chairs)==2,
        "a larger product should remain in stock when remaining handling units cannot fit one unit");
    require(n.simulation.module(sale).block_reason==BlockReason::ThroughputLimit,
        "sale point should report throughput exhaustion rather than missing stock");
    require(n.simulation.company(n.company).revenue==30,
        "sales revenue should reflect only the product units within shared throughput");
    n.simulation.step();
    require(n.simulation.stats().units_sold_b2c==5,
        "rotating product priority should let the previously deferred product sell on a later tick");
    require(n.simulation.inventory(boards).stock(Product::Boards)==0&&n.simulation.inventory(chairs).stock(Product::Chairs)==0,
        "both products should sell without exceeding per-tick handling limits");
    require(n.simulation.company(n.company).revenue==70,
        "revenue should include both products at their configured prices");
}

Quantity units_sold_at_price(Money price)
{
    BasicNetwork n;
    const auto stock = n.simulation.add_inventory_cell(n.factory, "Stock", StorageType::Generic, 1000);
    n.simulation.add_market_input_cell(n.factory, "Buy chairs", stock, Product::Chairs, 1000, 1000, 0, 1);
    const auto sale = n.simulation.add_sales_cell(n.factory, "Outlet", SaleChannel::B2C,
        {stock}, {{Product::Chairs, {100}}}, 1000);
    require(n.simulation.set_sale_price(sale, Product::Chairs, price), "configured offer price should be editable");
    n.simulation.set_market_demand({SaleChannel::B2C, Product::Chairs, 10, 100});
    n.simulation.run(3); // one delivery tick, followed by two stocked sales ticks
    return n.simulation.stats().units_sold_b2c;
}

void test_price_response_uses_reference_price_and_demand_cap()
{
    require(units_sold_at_price(50) == 26, "half-reference pricing should smoothly raise demand toward its two-times ceiling");
    require(units_sold_at_price(100) == 20, "reference price should receive the configured demand rate");
    require(units_sold_at_price(200) == 13, "double-reference pricing should reduce demand continuously");
    require(units_sold_at_price(400) == 8, "fractional demand should accumulate across ticks");

    BasicNetwork n;
    auto stock=n.simulation.add_inventory_cell(n.factory,"Stock",StorageType::Generic,10);
    auto outlet=n.simulation.add_sales_cell(n.factory,"Outlet",SaleChannel::B2C,{stock},{{Product::Chairs,{10}}},5);
    require(!n.simulation.set_sale_price(outlet,Product::Chairs,kMaxMarketPrice+1),
        "unsupported prices should be rejected");
    require_throws([&]{n.simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,kMaxMarketDemandPerTick+1,1});},
        "unsupported demand magnitudes should be rejected");
}

Quantity cumulative_single_unit_demand(Money price)
{
    BasicNetwork n;
    const auto stock=n.simulation.add_inventory_cell(n.factory,"Stock",StorageType::Generic,1000);
    n.simulation.add_market_input_cell(n.factory,"Free fixture supply",stock,Product::Chairs,1000,1000,0,1);
    const auto outlet=n.simulation.add_sales_cell(n.factory,"Outlet",SaleChannel::B2C,
        {stock},{{Product::Chairs,{price}}},1000);
    require(outlet!=0,"market fixture outlet should be created");
    n.simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,1,120});
    n.simulation.run(601); // one tick for delivery, then 600 ticks of market demand
    return n.simulation.stats().units_sold_b2c;
}

void test_fractional_demand_accumulates_smoothly_across_ticks()
{
    const auto at_reference=cumulative_single_unit_demand(120);
    const auto just_above=cumulative_single_unit_demand(121);
    const auto moderate_premium=cumulative_single_unit_demand(150);
    const auto double_reference=cumulative_single_unit_demand(240);
    require(at_reference==600,"reference price should sustain one unit of demand per tick");
    require(just_above>590&&just_above<at_reference,
        "a one-unit price increase should reduce cumulative demand slightly, not eliminate it");
    require(moderate_premium>470&&moderate_premium<just_above,
        "moderate premium pricing should produce a proportionate reduction over time");
    require(double_reference>=399&&double_reference<=401,
        "twice the reference price should accumulate approximately two-thirds of a unit per tick");
}

void test_profit_target_wins_and_persists_terminal_state()
{
    BasicNetwork n(0);
    const auto stock=n.simulation.add_inventory_cell(n.factory,"Stock",StorageType::Generic,10);
    n.simulation.add_market_input_cell(n.factory,"Free chair supply",stock,Product::Chairs,1,1,0,1);
    n.simulation.add_sales_cell(n.factory,"Million-dollar outlet",SaleChannel::B2C,
        {stock},{{Product::Chairs,{kVictoryNetProfit}}},5);
    n.simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,1,kVictoryNetProfit});
    n.simulation.run(100);
    require(n.simulation.outcome()==GameOutcome::Won,"earning the net-profit target should win");
    require(n.simulation.company(n.company).cash-n.simulation.company(n.company).starting_cash==kVictoryNetProfit,
        "victory should require net profit over starting cash rather than revenue alone");
    const auto terminal_tick=n.simulation.tick();
    n.simulation.run(10);
    require(n.simulation.tick()==terminal_tick,"a won game must not advance further ticks");

    std::stringstream save;
    n.simulation.save(save);
    const auto restored=Simulation::load(save);
    require(restored.outcome()==GameOutcome::Won&&restored.outcome_reason()==n.simulation.outcome_reason(),
        "save/load should preserve victory state and reason");
    require(restored.state_hash()==n.simulation.state_hash(),"terminal state should round-trip deterministically");
}

void test_furniture_starts_with_its_cash_and_profit_target()
{
    auto simulation = Simulation::make_furniture_scenario();
    const auto company = simulation.companies().begin()->first;
    require(simulation.company(company).starting_cash == 50'000 * kCentsPerDollar,
        "a new furniture run starts with $50,000");
    require(simulation.profit_target() == 1'000'000 * kCentsPerDollar,
        "a new furniture run targets $1,000,000 net profit");
    const auto outlet = std::find_if(simulation.modules().begin(), simulation.modules().end(),
        [](const auto& entry) { return entry.second.type == ModuleType::B2CSale; })->first;
    simulation.set_market_demand({SaleChannel::B2C, Product::Chairs, 100, simulation.profit_target()});
    require(simulation.set_sale_price(outlet, Product::Chairs, kVictoryNetProfit + 10'000),
        "test can sell above the previous one-sale profit target");
    simulation.run(20);
    require(simulation.company(company).cash - simulation.company(company).starting_cash >= kVictoryNetProfit &&
        simulation.outcome() == GameOutcome::InProgress, "the former target does not end a new run");
    require(simulation.set_sale_price(outlet, Product::Chairs, simulation.profit_target() + 10'000),
        "test can reach the new goal with a sale");
    simulation.run(30);
    require(simulation.outcome() == GameOutcome::Won &&
        simulation.company(company).cash - simulation.company(company).starting_cash >= simulation.profit_target(),
        "the new target is enforced as profit above starting cash");
}

void test_table_line_uses_existing_supply_and_shop()
{
    auto simulation = Simulation::make_furniture_scenario();
    const auto company = simulation.companies().begin()->first;
    const auto find_module = [&](std::string_view name) {
        const auto entry = std::find_if(simulation.modules().begin(), simulation.modules().end(),
            [&](const auto& item) { return item.second.name == name; });
        require(entry != simulation.modules().end(), "test module should exist");
        return entry->first;
    };
    const auto chairs = find_module("Chair production");
    const auto transfer = find_module("Supply Downtown Furniture Store");
    const auto retail = find_module("Local chair sales");
    const auto baseline = simulation.state_hash();
    require(!simulation.add_table_line(retail, transfer) && simulation.state_hash() == baseline,
        "rejected installation leaves the scenario unchanged");
    const auto line = simulation.add_table_line(transfer, retail);
    require(line && simulation.module(*line).input_inventories == simulation.module(chairs).input_inventories,
        "a second production line shares the chair line's input inventory");
    const auto configured = simulation.state_hash();
    require(!simulation.add_table_line(transfer, retail) && simulation.state_hash() == configured,
        "retrying installation does not duplicate the line or change the state");
    const auto& offers = simulation.module(retail).sale_offers;
    require(offers.at(Product::Chairs).unit_price == 120 && simulation.set_sale_price(retail, Product::Tables, 275),
        "the original outlet keeps its chair offer and prices tables separately");

    require(simulation.set_module_enabled(chairs, false), "pause chairs to isolate table revenue");
    require(simulation.set_module_enabled(find_module("Wholesale beams"), false), "pause timber sales to isolate table revenue");
    bool shipped = false;
    for (int tick = 0; tick < 100 && !shipped; ++tick) {
        simulation.step();
        shipped = std::any_of(simulation.shipments().begin(), simulation.shipments().end(),
            [](const auto& entry) { return entry.second.product == Product::Tables; });
    }
    require(shipped, "tables travel through the existing store delivery route");
    std::stringstream document;
    simulation.save(document);
    auto restored = Simulation::load(document);
    require(restored.state_hash() == simulation.state_hash(), "the new product and in-flight tables round trip");
    simulation.run(100);
    restored.run(100);
    require(simulation.stats().units_sold_b2c > 0 &&
        simulation.company(company).revenue == simulation.stats().units_sold_b2c * 275,
        "table sales are credited at their own price");
    require(simulation.state_hash() == restored.state_hash(), "restored production and table sales continue deterministically");
}

void test_legacy_save_resumes_with_its_original_target()
{
    Simulation original;
    original.create_company("Existing company", 50'000);
    std::stringstream saved;
    original.save(saved);
    auto version_five = saved.str();
    version_five.at(std::string("CAPITALISM_SIM_SAVE ").size()) = '5';
    const auto goal = version_five.rfind(" " + std::to_string(kVictoryNetProfit) + " ");
    require(goal != std::string::npos, "fixture finds the appended target field");
    version_five.erase(goal);
    std::stringstream legacy(version_five);
    const auto restored = Simulation::load(legacy);
    require(restored.profit_target() == kVictoryNetProfit && restored.state_hash() == original.state_hash(),
        "older saves retain their initial goal and state fingerprint");
}

void test_scenario_determinism_and_end_to_end_flow()
{
    auto first = Simulation::make_three_factory_scenario();
    auto second = Simulation::make_three_factory_scenario();
    first.run(600);
    second.run(600);
    require(first.state_hash() == second.state_hash(), "identical scenarios should have identical state hashes");
    require(first.stats().units_produced > 0, "scenario should produce goods");
    require(first.stats().units_transferred > 0, "scenario should use internal factory transfers");
    require(first.stats().units_sold_b2b > 0 && first.stats().units_sold_b2c > 0,
        "scenario should use both wholesale and local consumer sales");
    require(first.factories().size() == 4, "scenario should contain three production factories and a furniture store");
    for (const auto& item : first.factories())
        require(item.second.used_cells <= item.second.cell_capacity && item.second.cell_capacity <= kMaxFactoryCells,
            "scenario factories must obey their cell budgets");
}

void test_board_and_chair_recipe_variants_offer_cost_throughput_tradeoffs()
{
    const auto simulation=Simulation::make_three_factory_scenario();
    auto find_recipe=[&](const std::string& name)->const Recipe&{
        for(const auto& entry:simulation.recipes())if(entry.second.name==name)return entry.second;
        throw std::runtime_error("scenario recipe not found: "+name);
    };

    const auto& bulk_boards=find_recipe("Bulk-cut boards");
    const auto& rapid_boards=find_recipe("Rapid-cut boards");
    require(bulk_boards.outputs.at(Product::Boards)==4&&bulk_boards.inputs.at(Product::Logs)==3,
        "bulk boards should trade a larger log batch for four boards");
    require(bulk_boards.processing_cost*rapid_boards.outputs.at(Product::Boards)<
            rapid_boards.processing_cost*bulk_boards.outputs.at(Product::Boards),
        "bulk boards should have lower processing cost per output board");
    require(bulk_boards.duration_ticks*rapid_boards.outputs.at(Product::Boards)>
            rapid_boards.duration_ticks*bulk_boards.outputs.at(Product::Boards),
        "rapid boards should provide higher output throughput");

    const auto& economy_chair=find_recipe("Economy chair");
    const auto& express_chair=find_recipe("Express chair");
    require(economy_chair.outputs.at(Product::Chairs)==1&&express_chair.outputs.at(Product::Chairs)==1,
        "chair variants should produce comparable single-chair units");
    require(economy_chair.processing_cost<express_chair.processing_cost&&
            economy_chair.duration_ticks>express_chair.duration_ticks,
        "economy and express chairs should offer a clear cost-versus-throughput choice");
    require(express_chair.inputs.at(Product::Beams)>economy_chair.inputs.at(Product::Beams),
        "express chairs should consume more timber input to increase throughput");
}

void test_scenario_input_targets_leave_room_for_finished_goods()
{
    auto simulation=Simulation::make_three_factory_scenario();
    ModuleId chair_sale=0;
    ModuleId chair_line=0;
    ModuleId factory_c_inventory=0;
    for(const auto& entry:simulation.modules()){
        const auto& module=entry.second;
        if(module.type==ModuleType::B2CSale&&module.sale_offers.count(Product::Chairs))chair_sale=module.id;
        if(module.type==ModuleType::Manufacturing&&module.recipe_id&&simulation.recipes().at(*module.recipe_id).name=="Assemble chair")chair_line=module.id;
        if(module.name=="Factory C inventory")factory_c_inventory=module.id;
    }
    require(chair_sale&&chair_line&&factory_c_inventory,"scenario should expose its chair line and shared inventory");
    require(simulation.set_sale_price(chair_sale,Product::Chairs,900),"fixture should set a test price near production demand");
    simulation.run(6000);
    const auto& inventory=simulation.inventory(factory_c_inventory);
    require(inventory.used_capacity()+inventory.reserved_capacity()<=inventory.capacity(),
        "scenario buffers must never exceed shared Factory C capacity");
    require(inventory.free_capacity()>=product_definition(Product::Chairs).handling_units,
        "input targets should leave room for at least one chair output unit");
    require(simulation.stats().units_sold_b2c>=1190,
        "balanced long-run demand should keep the chair line selling near its 1-per-5-tick capacity");
    require(simulation.module(chair_line).block_reason!=BlockReason::OutputStorageFull,
        "chair production should not deadlock against oversized input stock targets");
}

void test_state_hash_covers_configuration_and_reversible_changes()
{
    auto simulation=Simulation::make_three_factory_scenario();
    const auto original=simulation.state_hash();
    ModuleId retail=0;
    for(const auto& entry:simulation.modules())if(entry.second.type==ModuleType::B2CSale){retail=entry.first;break;}
    require(retail!=0,"scenario should expose a B2C sale module");

    require(simulation.set_sale_price(retail,Product::Chairs,121),"scenario offer should be editable");
    require(simulation.state_hash()!=original,"sale price changes should affect the state hash");
    require(simulation.set_sale_price(retail,Product::Chairs,120),"offer price should be restorable");
    require(simulation.state_hash()==original,"restoring configuration should restore the original state hash");

    require(simulation.set_module_enabled(retail,false),"sale module should be disableable");
    require(simulation.state_hash()!=original,"module enabled state should affect the state hash");
    require(simulation.set_module_enabled(retail,true),"sale module should be re-enableable");
    require(simulation.state_hash()==original,"re-enabling the module should restore the original hash");

    simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,2,120});
    require(simulation.state_hash()!=original,"market demand changes should affect the state hash");
    simulation.set_market_demand({SaleChannel::B2C,Product::Chairs,1,120,30,50,20});
    require(simulation.state_hash()!=original,"regional demographic shares should affect the state hash");
}

struct HashFixtureOptions {
    std::string company_name="Company";
    std::string factory_name="Factory";
    std::string input_name="Input stock";
    std::string recipe_name="Make boards";
    std::string market_name="Buy logs";
    std::string production_name="Production";
    std::string sale_name="Wholesale";
    Money starting_cash=1000;
    std::uint8_t factory_cells=12;
    Quantity input_capacity=80;
    StorageType auxiliary_storage=StorageType::Freezer;
    Quantity auxiliary_capacity=20;
    Tick recipe_duration=3;
    Money processing_cost=5;
    Quantity output_quantity=2;
    Quantity market_target=10;
    Quantity market_order=2;
    Money market_price=4;
    Tick market_delay=2;
    Money market_delivery_cost=1;
    Money sale_price=20;
    Quantity sale_throughput=12;
    bool sale_enabled=true;
    Quantity demand=8;
    Money reference_price=20;
};

std::string make_hash_fixture(const HashFixtureOptions& options)
{
    Simulation simulation;
    const auto company=simulation.create_company(options.company_name,options.starting_cash);
    const auto factory=simulation.create_factory(options.factory_name,company,options.factory_cells);
    const auto input=simulation.add_inventory_cell(factory,options.input_name,StorageType::Generic,options.input_capacity);
    const auto output=simulation.add_inventory_cell(factory,"Finished stock",StorageType::Generic,80);
    simulation.add_inventory_cell(factory,"Auxiliary",options.auxiliary_storage,options.auxiliary_capacity);
    const auto recipe=simulation.create_recipe(options.recipe_name,{{Product::Logs,1}},{{Product::Boards,options.output_quantity}},options.recipe_duration,options.processing_cost);
    simulation.add_market_input_cell(factory,options.market_name,input,Product::Logs,options.market_target,options.market_order,
        options.market_price,options.market_delay,options.market_delivery_cost);
    const auto production=simulation.add_manufacturing_cell(factory,options.production_name,recipe,{input},{output});
    (void)production;
    const auto sale=simulation.add_sales_cell(factory,options.sale_name,SaleChannel::B2B,{output},
        {{Product::Boards,{options.sale_price}}},options.sale_throughput);
    simulation.set_module_enabled(sale,options.sale_enabled);
    simulation.set_market_demand({SaleChannel::B2B,Product::Boards,options.demand,options.reference_price});
    return simulation.state_hash();
}

void test_state_hash_field_coverage_matrix()
{
    const HashFixtureOptions baseline;
    const auto expected=make_hash_fixture(baseline);
    auto require_distinct=[&](auto change,const std::string& field){
        auto variant=baseline;
        change(variant);
        require(make_hash_fixture(variant)!=expected,"state hash should include "+field);
    };
    require_distinct([](auto& v){v.company_name="Renamed company";},"company name");
    require_distinct([](auto& v){v.starting_cash++;},"company cash");
    require_distinct([](auto& v){v.factory_name="Renamed factory";},"factory name");
    require_distinct([](auto& v){v.factory_cells++;},"factory cell capacity");
    require_distinct([](auto& v){v.input_name="Renamed inventory";},"inventory module name");
    require_distinct([](auto& v){v.input_capacity++;},"inventory capacity");
    require_distinct([](auto& v){v.auxiliary_storage=StorageType::Liquid;},"inventory storage type");
    require_distinct([](auto& v){v.recipe_name="Renamed recipe";},"recipe name");
    require_distinct([](auto& v){v.recipe_duration++;},"recipe duration");
    require_distinct([](auto& v){v.processing_cost++;},"recipe processing cost");
    require_distinct([](auto& v){v.output_quantity++;},"recipe outputs");
    require_distinct([](auto& v){v.market_name="Renamed market input";},"market-input module name");
    require_distinct([](auto& v){v.market_target++;},"market-input target");
    require_distinct([](auto& v){v.market_order++;},"market-input order limit");
    require_distinct([](auto& v){v.market_price++;},"market-input purchase price");
    require_distinct([](auto& v){v.market_delay++;},"market-input delivery delay");
    require_distinct([](auto& v){v.market_delivery_cost++;},"market-input delivery cost");
    require_distinct([](auto& v){v.production_name="Renamed production";},"manufacturing module name");
    require_distinct([](auto& v){v.sale_name="Renamed sales point";},"sales module name");
    require_distinct([](auto& v){v.sale_price++;},"sales offer price");
    require_distinct([](auto& v){v.sale_throughput++;},"sales throughput");
    require_distinct([](auto& v){v.sale_enabled=false;},"module enabled state");
    require_distinct([](auto& v){v.demand++;},"regional demand amount");
    require_distinct([](auto& v){v.reference_price++;},"regional reference price");

    auto first=Simulation::make_three_factory_scenario();
    auto second=Simulation::make_three_factory_scenario();
    const auto before=first.state_hash();
    first.step();
    second.step();
    require(first.state_hash()==second.state_hash(),"identical pending shipments should hash identically");
    require(first.state_hash()!=before,"dispatching a market shipment should change the state hash");
    first.step();
    require(first.state_hash()!=second.state_hash(),"shipment arrival and resulting state should change the hash");
}

void test_versioned_save_load_preserves_full_state_and_continuation()
{
    auto original=Simulation::make_three_factory_scenario();
    for(const auto& module:original.modules())
        if(module.second.type==ModuleType::B2CSale&&module.second.sale_offers.count(Product::Chairs))
            require(original.set_sale_price(module.first,Product::Chairs,121),
                "save fixture should configure a fractional-demand price");
    original.run(47);
    bool has_batch=false;
    for(const auto& module:original.modules())has_batch=has_batch||module.second.active_batch.has_value();
    require(has_batch,"save fixture should include production in progress");
    require(!original.shipments().empty(),"save fixture should include shipments in transit");

    std::stringstream saved;
    original.save(saved);
    require(saved.str().find("CAPITALISM_SIM_SAVE 6") == 0,"save should declare its format and version");
    auto restored=Simulation::load(saved);
    require(restored.state_hash()==original.state_hash(),"loading should restore every hashed field exactly");
    require(restored.profit_target() == kFurnitureProfitTarget, "saving preserves the furniture scenario's target");
    original.run(253);
    restored.run(253);
    require(restored.state_hash()==original.state_hash(),
        "restored batches, deliveries, costs, and counters should continue deterministically");
}

void test_save_load_rejects_invalid_or_unsupported_files()
{
    std::stringstream wrong_version("CAPITALISM_SIM_SAVE 999\n");
    require_throws([&]{(void)Simulation::load(wrong_version);},"unknown save versions should be rejected");
    std::stringstream truncated("CAPITALISM_SIM_SAVE 3\n0 1 1");
    require_throws([&]{(void)Simulation::load(truncated);},"truncated saves should be rejected");

    auto simulation=Simulation::make_three_factory_scenario();
    std::stringstream valid;
    simulation.save(valid);
    auto content=valid.str()+" unexpected-trailing-data";
    std::stringstream trailing(content);
    require_throws([&]{(void)Simulation::load(trailing);},"unrecognized trailing data should be rejected");
}

void test_long_run_save_resume_soak_is_deterministic()
{
    auto uninterrupted=Simulation::make_three_factory_scenario();
    auto resumed=Simulation::make_three_factory_scenario();
    uninterrupted.run(5000);
    resumed.run(5000);
    std::stringstream checkpoint;
    resumed.save(checkpoint);
    resumed=Simulation::load(checkpoint);
    uninterrupted.run(5000);
    resumed.run(5000);
    require(uninterrupted.tick()==10000&&resumed.tick()==10000,"soak runs should reach the expected tick");
    require(uninterrupted.state_hash()==resumed.state_hash(),"10,000-tick save/resume run should equal uninterrupted run");
    for(const auto& module:resumed.modules())if(module.second.inventory){
        const auto& inventory=*module.second.inventory;
        require(inventory.used_capacity()+inventory.reserved_capacity()<=inventory.capacity(),
            "inventory stock and reservations must remain within capacity during soak");
        for(const auto& stock:inventory.stock_by_product())
            require(stock.second>=0&&inventory.stock_value(stock.first)>=0,
                "soak should preserve nonnegative quantities and carrying values");
    }
}

void test_ten_thousand_tick_pricing_scenarios_are_deterministic_and_valid()
{
    struct PriceCase {
        Money price;
        GameOutcome expected_outcome;
        const char* label;
    };
    const PriceCase cases[]={
        {60,GameOutcome::InProgress,"discount pricing"},
        {120,GameOutcome::InProgress,"reference pricing"},
        {1080,GameOutcome::InProgress,"premium pricing"},
    };

    for(const auto& price_case:cases){
        auto run_case=[&](){
            auto simulation=Simulation::make_three_factory_scenario();
            ModuleId chair_sale=0;
            for(const auto& entry:simulation.modules()){
                const auto& module=entry.second;
                if(module.type==ModuleType::B2CSale&&module.sale_offers.count(Product::Chairs))
                    chair_sale=module.id;
            }
            require(chair_sale!=0,"pricing soak should find the chair consumer sales module");
            require(simulation.set_sale_price(chair_sale,Product::Chairs,price_case.price),
                "pricing soak should accept each configured price");
            simulation.run(10000);
            return simulation;
        };

        auto first=run_case();
        auto replay=run_case();
        require(first.tick()<=10000&&first.tick()>0,
            std::string(price_case.label)+" should advance until its terminal state or 10,000 ticks");
        require(first.outcome()==price_case.expected_outcome,
            std::string(price_case.label)+" should reach the expected 10,000-tick outcome");
        require(first.state_hash()==replay.state_hash(),
            std::string(price_case.label)+" should reproduce the same full state hash");
        require(first.tick()==replay.tick()&&first.outcome()==replay.outcome(),
            std::string(price_case.label)+" should reproduce its stop tick and outcome");
        require(first.stats().units_produced>0&&first.stats().units_purchased>0,
            std::string(price_case.label)+" should exercise purchasing and production");
        require(first.stats().units_sold_b2b>0&&first.stats().units_sold_b2c>0,
            std::string(price_case.label)+" should exercise wholesale and consumer sales");

        for(const auto& company:first.companies()){
            require(company.second.cash>=0,
                std::string(price_case.label)+" must never leave a company with negative cash");
            if(company.second.cash-company.second.starting_cash>=first.profit_target())
                require(first.outcome()==GameOutcome::Won,
                    "reaching the net-profit target must set the victory outcome");
        }
        for(const auto& module:first.modules())if(module.second.inventory){
            const auto& inventory=*module.second.inventory;
            require(inventory.used_capacity()+inventory.reserved_capacity()<=inventory.capacity(),
                std::string(price_case.label)+" must keep stock and reservations within capacity");
            for(const auto& stock:inventory.stock_by_product())
                require(stock.second>=0&&inventory.stock_value(stock.first)>=0,
                    std::string(price_case.label)+" must preserve nonnegative stock and cost basis");
        }
    }
}

void test_chair_recipe_variants_change_ten_thousand_tick_network_results()
{
    struct RecipeRun {
        Simulation simulation;
        ModuleId chair_line=0;
    };
    auto run_recipe=[](const std::string& selected_name){
        RecipeRun result{Simulation::make_three_factory_scenario(),0};
        RecipeId selected_id=0;
        RecipeId standard_id=0;
        for(const auto& entry:result.simulation.recipes()){
            if(entry.second.name==selected_name)selected_id=entry.first;
            if(entry.second.name=="Assemble chair")standard_id=entry.first;
        }
        for(const auto& entry:result.simulation.modules()){
            const auto& module=entry.second;
            if(module.type==ModuleType::Manufacturing&&module.recipe_id&&*module.recipe_id==standard_id)
                result.chair_line=module.id;
        }
        require(selected_id!=0&&standard_id!=0&&result.chair_line!=0,
            "recipe comparison should find the selected recipe and default chair line");
        if(selected_id!=standard_id)
            require(result.simulation.set_manufacturing_recipe(result.chair_line,selected_id),
                "recipe comparison should select an alternate recipe before simulation");
        result.simulation.run(10000);
        return result;
    };

    auto economy=run_recipe("Economy chair");
    auto economy_replay=run_recipe("Economy chair");
    auto standard=run_recipe("Assemble chair");
    auto standard_replay=run_recipe("Assemble chair");
    auto express=run_recipe("Express chair");
    auto express_replay=run_recipe("Express chair");

    const auto verify_run=[](const RecipeRun& run,const RecipeRun& replay,const std::string& label){
        require(run.simulation.tick()==10000&&run.simulation.outcome()==GameOutcome::InProgress,
            label+" should complete the full 10,000-tick comparison");
        require(run.simulation.state_hash()==replay.simulation.state_hash(),
            label+" should reproduce the same final state on replay");
        require(run.simulation.module(run.chair_line).recipe_id==replay.simulation.module(replay.chair_line).recipe_id,
            label+" should preserve the selected recipe through deterministic replay");
    };
    verify_run(economy,economy_replay,"economy recipe");
    verify_run(standard,standard_replay,"standard recipe");
    verify_run(express,express_replay,"express recipe");

    require(economy.simulation.stats().units_sold_b2c<standard.simulation.stats().units_sold_b2c,
        "slower economy chairs should sell fewer chairs than the standard recipe");
    require(express.simulation.stats().units_sold_b2c>economy.simulation.stats().units_sold_b2c&&
            express.simulation.stats().units_sold_b2c<standard.simulation.stats().units_sold_b2c,
        "express chairs should outperform economy chairs, while remaining constrained by shared inputs");
    const auto economy_profit=economy.simulation.company(1).cash-economy.simulation.company(1).starting_cash;
    const auto standard_profit=standard.simulation.company(1).cash-standard.simulation.company(1).starting_cash;
    const auto express_profit=express.simulation.company(1).cash-express.simulation.company(1).starting_cash;
    require(economy_profit>express_profit&&standard_profit>economy_profit,
        "whole-network profit should rank standard first, economy second, and express last");
    require(express.simulation.stats().units_sold_b2b<standard.simulation.stats().units_sold_b2b,
        "express chair production should divert beams from wholesale sales");
}

} // namespace

int main()
{
    const std::vector<std::pair<std::string,void(*)()>> tests={
        {"inventory compatibility, weighted capacity, and reservations",test_inventory_compatibility_capacity_and_reservations},
        {"factory cell budget and sales connections",test_factory_cell_budget_and_connections},
        {"transactional rejection of invalid module configurations",test_rejected_module_configuration_is_transactional},
        {"market delivery timing and purchase accounting",test_market_purchase_delivery_and_cash_accounting},
        {"failed deliveries preserve stock, reservations, and accounting",test_failed_delivery_keeps_stock_and_counters_consistent},
        {"failed batches preserve every output and production accounting",test_failed_batch_completion_preserves_all_outputs},
        {"sales status reflects realized sales",test_offered_price_status_respects_actual_sales},
        {"core terminal actions preserve state",test_terminal_actions_share_the_core_guard},
        {"material and labor quality with paid training",test_quality_from_materials_labor_and_training},
        {"market target reservations and purchase blockers",test_market_input_targets_pending_orders_and_block_reasons},
        {"production timing, input consumption, output, and costs",test_manufacturing_inputs_outputs_and_block_reasons},
        {"multi-output product cost allocation",test_cost_basis_flows_through_multi_output_production},
        {"manufacturing recipe selection and active-batch safety",test_manufacturing_recipe_can_change_only_between_batches},
        {"multi-input recipe atomicity",test_multi_input_recipe_is_atomic_when_input_missing},
        {"output-capacity production blocking",test_output_capacity_blocks_without_consuming_inputs},
        {"concurrent production output reservations",test_concurrent_production_reserves_shared_output_capacity},
        {"production cash contention",test_simultaneous_lines_cannot_overspend_company_cash},
        {"internal transfers, costs, targets, and sale demand",test_internal_transfer_and_shared_market_demand},
        {"transfer destination and cash diagnostics",test_internal_transfer_destination_and_cash_diagnostics},
        {"shared multi-product transfer throughput",test_internal_transfer_throughput_rotates_across_products},
        {"shared inventory and demand across outlets",test_sales_outlets_share_inventory_and_demand},
        {"demographic price-quality preferences",test_demographic_price_quality_preferences},
        {"equal-price competitors rotate sales priority",test_equal_price_competitors_rotate_sales_priority},
        {"three-firm shared-market recipe competition",test_three_firm_recipe_competition_scenario_is_deterministic},
        {"shared multi-product sales throughput",test_sales_throughput_is_shared_across_products_and_inventories},
        {"price-response curve and range validation",test_price_response_uses_reference_price_and_demand_cap},
        {"fractional demand accumulates smoothly across ticks",test_fractional_demand_accumulates_smoothly_across_ticks},
        {"profit target wins and terminal state persists",test_profit_target_wins_and_persists_terminal_state},
        {"furniture starting cash and victory target",test_furniture_starts_with_its_cash_and_profit_target},
        {"legacy save keeps the original profit target",test_legacy_save_resumes_with_its_original_target},
        {"table production shares the existing furniture supply and shop",test_table_line_uses_existing_supply_and_shop},
        {"three-factory deterministic end-to-end scenario",test_scenario_determinism_and_end_to_end_flow},
        {"board and chair recipe cost/throughput tradeoffs",test_board_and_chair_recipe_variants_offer_cost_throughput_tradeoffs},
        {"long-run scenario buffers leave finished-goods capacity",test_scenario_input_targets_leave_room_for_finished_goods},
        {"state-hash reversible configuration changes",test_state_hash_covers_configuration_and_reversible_changes},
        {"state-hash field coverage and shipment transitions",test_state_hash_field_coverage_matrix},
        {"versioned save/load and deterministic continuation",test_versioned_save_load_preserves_full_state_and_continuation},
        {"save corruption and version rejection",test_save_load_rejects_invalid_or_unsupported_files},
        {"10,000-tick save/resume soak",test_long_run_save_resume_soak_is_deterministic},
        {"10,000-tick discount, reference, and premium price simulations",test_ten_thousand_tick_pricing_scenarios_are_deterministic_and_valid},
        {"10,000-tick economy, standard, and express chair recipe comparison",test_chair_recipe_variants_change_ten_thousand_tick_network_results},
    };
    std::size_t passed=0;
    try {
        for(const auto& test:tests){test.second();++passed;std::cout<<"[PASS] "<<test.first<<'\n';}
    } catch (const std::exception& error) {
        std::cerr << "[FAIL] after "<<passed<<" cases and "<<assertion_count<<" assertions: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    std::cout<<"Passed "<<passed<<" test cases and "<<assertion_count<<" assertions.\n";
    return EXIT_SUCCESS;
}
