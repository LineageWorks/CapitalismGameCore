// SPDX-License-Identifier: MPL-2.0

/**
 * @file
 * @brief Headless simulation state, tick advancement, scenarios, and versioned persistence.
 *
 * Advance simulation time explicitly in ticks. Monetary values are integer
 * cents. Persistence reads and writes caller-provided C++ streams.
 */

#pragma once

#include <cstdint>
#include <cstddef>
#include <array>
#include <iosfwd>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace capitalism::sim {

// Quantities are physical product units. Money is an integer count of cents,
// with 100 cents per dollar. Inventory capacities and throughput use handling units.
using Tick = std::uint64_t;
using Quantity = std::int64_t;
using Money = std::int64_t;
using Quality = std::uint8_t;
using Id = std::uint32_t;
using CompanyId = Id;
using FactoryId = Id;
using ModuleId = Id;
using RecipeId = Id;
using ShipmentId = Id;

constexpr std::uint8_t kMaxFactoryCells = 20;
constexpr std::size_t kMaxSaleInventoryConnections = 2;
constexpr Quantity kMaxMarketDemandPerTick = 1'000'000'000;
constexpr Money kCentsPerDollar = 100;
constexpr Money kMaxMarketPrice = 1'000'000'000;
// Fixed-point precision used to carry fractional market demand across ticks.
constexpr Quantity kDemandFractionScale = 1'000'000;
constexpr Money kVictoryNetProfit = 1'000'000;
constexpr Money kFurnitureStartingCash = 50'000 * kCentsPerDollar;
constexpr Money kFurnitureProfitTarget = 1'000'000 * kCentsPerDollar;
constexpr Quality kMaxProductQuality = 100;
constexpr Quality kDefaultProductQuality = 100;
constexpr Quality kMaterialQualityWeightPercent = 80;
constexpr Quality kLaborQualityWeightPercent = 20;
constexpr Money kLaborTrainingCostPerSkillPoint = 500;
constexpr Money kFactoryConstructionCost = 25'000;
constexpr Money kFactoryMinimumCashReserve = 10'000;
constexpr std::uint64_t kLaborBatchesPerSkillPoint = 1'000;
constexpr std::uint8_t kRichMarketSharePercent = 20;
constexpr std::uint8_t kMiddleClassMarketSharePercent = 50;
constexpr std::uint8_t kPoorMarketSharePercent = 30;
constexpr std::uint8_t kRichQualityPricePremiumPercent = 50;
constexpr std::uint8_t kMiddleClassQualityPricePremiumPercent = 20;
constexpr std::uint8_t kPoorQualityPricePremiumPercent = 5;

enum class Product : std::uint8_t {
    Logs,
    Boards,
    Beams,
    Cotton,
    Textile,
    Chairs,
    Milk,
    FrozenFish,
    Tables,
};

enum class StorageType : std::uint8_t {
    Generic,
    Liquid,
    Freezer,
};

enum class ModuleType : std::uint8_t {
    MarketInput,
    Manufacturing,
    Inventory,
    B2BSale,
    InternalSale,
    B2CSale,
};

enum class SaleChannel : std::uint8_t {
    B2B,
    B2C,
};

enum class BlockReason : std::uint8_t {
    None,
    Disabled,
    ActiveBatch,
    MissingInput,
    OutputStorageFull,
    InsufficientCash,
    CostOverflow,
    NoDemand,
    MissingStock,
    WaitingForDelivery,
    TargetStockReached,
    DestinationStorageFull,
    ThroughputLimit,
};

enum class GameOutcome : std::uint8_t {
    InProgress,
    Won,
    Lost,
};

std::string_view game_outcome_name(GameOutcome outcome);
std::string format_dollars(Money cents);

struct ProductDefinition {
    Product product = Product::Logs;
    std::string_view name;
    StorageType storage_type = StorageType::Generic;
    Quantity handling_units = 1;
};

std::string_view product_name(Product product);
const ProductDefinition& product_definition(Product product);
std::string_view storage_type_name(StorageType type);
std::string_view module_type_name(ModuleType type);
std::string_view block_reason_name(BlockReason reason);

class Inventory {
public:
    Inventory() = default;
    Inventory(StorageType type, Quantity capacity_handling_units);

    StorageType storage_type() const;
    Quantity capacity() const;
    Quantity used_capacity() const;
    Quantity reserved_capacity() const;
    Quantity free_capacity() const;
    Quantity stock(Product product) const;
    Quality quality(Product product) const;
    // Integer weighted-average valuation; any division remainder stays with
    // remaining stock and is applied when its final units are removed.
    Money stock_value(Product product) const;
    Money unit_cost(Product product) const;
    bool cost_for_removal(Product product, Quantity amount, Money& value) const;
    Quantity free_stock(Product product) const;
    Quantity physical_quantity() const;
    const std::map<Product, Quantity>& stock_by_product() const;

    bool accepts(Product product) const;
    // Capacity operations take handling units; add/remove operations take products.
    bool can_add(Product product, Quantity amount) const;
    bool add_stock(Product product, Quantity amount);
    bool add_stock(Product product, Quantity amount, Money total_value);
    bool add_stock(Product product, Quantity amount, Money total_value, Quality quality);
    bool remove_stock(Product product, Quantity amount);
    bool remove_stock(Product product, Quantity amount, Money* removed_value);
    bool reserve_capacity(Quantity handling_units);
    bool release_capacity(Quantity handling_units);

private:
    friend class Simulation;

    bool receive_reserved_stock(Product product, Quantity quantity, Money total_value, Quality quality);

    StorageType type_ = StorageType::Generic;
    Quantity capacity_handling_units_ = 0;
    Quantity reserved_capacity_handling_units_ = 0;
    std::map<Product, Quantity> stock_;
    std::map<Product, Money> stock_value_;
    std::map<Product, Quality> quality_;
};

struct Recipe {
    RecipeId id = 0;
    std::string name;
    std::map<Product, Quantity> inputs;
    std::map<Product, Quantity> outputs;
    Tick duration_ticks = 1;
    // Charged once when a batch starts. Inputs are consumed then; outputs arrive
    // only when the batch completes.
    Money processing_cost = 0;
};

struct ProductionBatch {
    RecipeId recipe_id = 0;
    Tick start_tick = 0;
    Tick finish_tick = 0;
    // Output space is reserved at batch start, preventing in-flight production
    // from overfilling storage when the batch completes.
    std::map<ModuleId, std::map<Product, Quantity>> output_allocations;
    // Input carrying value plus processing cost, allocated by physical output
    // quantity; integer remainder goes to the final module/product map entry.
    std::map<ModuleId, std::map<Product, Money>> output_cost_allocations;
    std::map<ModuleId, std::map<Product, Quality>> output_quality_allocations;
};

// An automatic external-market buyer. target_stock includes on-hand plus
// already-dispatched inbound units. Prices are per product unit; delivery cost
// is per handling unit and is charged when the order is dispatched.
struct MarketInputRule {
    ModuleId destination_inventory = 0;
    Product product = Product::Logs;
    Quantity target_stock = 0;
    Quantity max_order_per_tick = 0;
    Money unit_price = 0;
    Tick delivery_ticks = 1;
    Money delivery_cost_per_handling_unit = 0;
    Quality quality = kDefaultProductQuality;
};

// Moves goods between factories owned by the same company. Throughput and cost
// are measured in handling units; target_stock is per-product inventory quantity.
struct InternalTransferRule {
    std::vector<ModuleId> source_inventories;
    ModuleId destination_inventory = 0;
    std::map<Product, Quantity> target_stock;
    Quantity max_handling_units_per_tick = 0;
    Tick delivery_ticks = 1;
    Money cost_per_handling_unit = 0;
};

struct SaleOffer {
    // Price per physical product unit in the configured currency.
    Money unit_price = 0;
};

struct FactoryModule {
    ModuleId id = 0;
    FactoryId factory_id = 0;
    std::string name;
    ModuleType type = ModuleType::Inventory;
    std::uint8_t footprint_cells = 1;
    bool enabled = true;

    std::optional<Inventory> inventory;
    std::optional<RecipeId> recipe_id;
    std::vector<ModuleId> input_inventories;
    std::vector<ModuleId> output_inventories;
    std::vector<ModuleId> connected_inventories;
    std::optional<MarketInputRule> market_input;
    std::optional<InternalTransferRule> internal_transfer;
    std::map<Product, SaleOffer> sale_offers;
    Quantity max_handling_units_per_tick = 0;
    std::optional<ProductionBatch> active_batch;
    BlockReason block_reason = BlockReason::None;
    std::string block_detail;
};

struct Factory {
    FactoryId id = 0;
    CompanyId owner = 0;
    std::string name;
    std::uint8_t cell_capacity = 1;
    std::uint8_t used_cells = 0;
    std::vector<ModuleId> modules;
};

struct MarketDemandRule {
    SaleChannel channel = SaleChannel::B2B;
    Product product = Product::Logs;
    Quantity units_per_tick = 0;
    // Reference point for the regional price-demand curve. Fractional units
    // accrue across ticks; the cheapest active offer determines demand and
    // outlet priority. Demand approaches twice the base rate for free goods.
    Money reference_price = 1;
    // B2C market composition. These percentages must sum to 100; B2B ignores them.
    std::uint8_t rich_share_percent = kRichMarketSharePercent;
    std::uint8_t middle_class_share_percent = kMiddleClassMarketSharePercent;
    std::uint8_t poor_share_percent = kPoorMarketSharePercent;
};

struct Shipment {
    ShipmentId id = 0;
    std::optional<ModuleId> source_inventory;
    ModuleId destination_inventory = 0;
    Product product = Product::Logs;
    Quantity quantity = 0;
    // Total carried value for the shipment, including applicable transport fees.
    Money total_cost = 0;
    Quality quality = kDefaultProductQuality;
    Tick dispatch_tick = 0;
    Tick arrival_tick = 0;
    bool market_purchase = false;
};

struct Company {
    CompanyId id = 0;
    std::string name;
    Money cash = 0;
    Money starting_cash = 0;
    Money revenue = 0;
    Money operating_expenses = 0;
    // Informational cost basis of goods sold; not charged again as an expense.
    Money cost_of_goods_sold = 0;
    // Counts external B2B/B2C sales; internal transfers are not revenue.
    Quantity units_sold = 0;
    std::uint64_t labor_skill = 50;
    std::uint64_t labor_experience_batches = 0;
};

struct SimulationStats {
    Quantity units_produced = 0;
    Quantity units_purchased = 0;
    Quantity units_transferred = 0;
    Quantity units_sold_b2b = 0;
    Quantity units_sold_b2c = 0;
    Quantity unfilled_market_demand = 0;
    Money market_transport_costs = 0;
    Money internal_transport_costs = 0;
    Quantity units_sold_rich = 0;
    Quantity units_sold_middle_class = 0;
    Quantity units_sold_poor = 0;
};

class Simulation {
public:
    Simulation() = default;
    static constexpr unsigned save_version = 6;

    static Simulation make_three_factory_scenario();
    static Simulation make_furniture_scenario() { return make_three_factory_scenario(); }
    static Simulation make_recipe_competition_scenario();

    CompanyId create_company(std::string name, Money starting_cash);
    FactoryId create_factory(std::string name, CompanyId owner, std::uint8_t cell_capacity);
    RecipeId create_recipe(
        std::string name,
        std::map<Product, Quantity> inputs,
        std::map<Product, Quantity> outputs,
        Tick duration_ticks,
        Money processing_cost);

    ModuleId add_inventory_cell(
        FactoryId factory,
        std::string name,
        StorageType storage_type,
        Quantity capacity_handling_units);
    ModuleId add_market_input_cell(
        FactoryId factory,
        std::string name,
        ModuleId destination_inventory,
        Product product,
        Quantity target_stock,
        Quantity max_order_per_tick,
        Money unit_price,
        Tick delivery_ticks,
        Money delivery_cost_per_handling_unit = 0,
        Quality quality = kDefaultProductQuality);
    ModuleId add_manufacturing_cell(
        FactoryId factory,
        std::string name,
        RecipeId recipe,
        std::vector<ModuleId> input_inventories,
        std::vector<ModuleId> output_inventories);
    ModuleId add_sales_cell(
        FactoryId factory,
        std::string name,
        SaleChannel channel,
        std::vector<ModuleId> connected_inventories,
        std::map<Product, SaleOffer> offers,
        Quantity max_handling_units_per_tick);
    ModuleId add_internal_transfer_cell(
        FactoryId factory,
        std::string name,
        InternalTransferRule rule);

    void set_market_demand(MarketDemandRule rule);
    bool set_manufacturing_recipe(ModuleId manufacturing_cell, RecipeId recipe);
    bool set_sale_price(ModuleId sale_cell, Product product, Money price);
    bool set_module_enabled(ModuleId module, bool enabled);
    bool train_labor(CompanyId company, std::uint64_t skill_points);
    // Builds the current prototype's standardized chair factory, sourcing beams
    // and textiles from the open market and selling chairs to regional demand.
    // Construction is charged as an expense and preserves a minimum cash reserve.
    std::optional<std::pair<FactoryId, FactoryId>> build_chair_factory(CompanyId company, RecipeId recipe);
    // Add a table line to a furniture factory that already supplies a store.
    // The line shares the transfer's source inventory and the store's sales cell.
    std::optional<ModuleId> add_table_line(ModuleId transfer, ModuleId retail_sales);

    // Tick phases: arrivals, batch completion, market purchases, internal
    // deliveries, B2B sales, B2C sales, then start eligible production batches.
    void step();
    void run(Tick number_of_ticks);

    Tick tick() const;
    GameOutcome outcome() const;
    Money profit_target() const;
    CompanyId outcome_company() const;
    const std::string& outcome_reason() const;
    std::string outcome_message() const;
    const SimulationStats& stats() const;
    const std::map<CompanyId, Company>& companies() const;
    const std::map<FactoryId, Factory>& factories() const;
    const std::map<ModuleId, FactoryModule>& modules() const;
    const std::map<RecipeId, Recipe>& recipes() const;
    const std::map<ShipmentId, Shipment>& shipments() const;
    const std::map<std::pair<SaleChannel, Product>, MarketDemandRule>& market_demand_rules() const;

    const Company& company(CompanyId id) const;
    const Factory& factory(FactoryId id) const;
    const FactoryModule& module(ModuleId id) const;
    const Inventory& inventory(ModuleId inventory_cell) const;

    // Stable diagnostic fingerprint for comparing deterministic runs; not cryptographic.
    std::string state_hash() const;
    std::string summary() const;

    // Versioned, deterministic text serialization. The caller owns the stream
    // and any filesystem/path policy. Load rejects unknown versions/corruption.
    void save(std::ostream& output) const;
    static Simulation load(std::istream& input);

private:
    ModuleId add_module(FactoryId factory, std::string name, ModuleType type);
    void validate_inventory_connections(FactoryId factory, const std::vector<ModuleId>& inventories) const;

    void process_arrivals();
    void complete_production();
    void process_market_inputs();
    void process_internal_transfers();
    void process_sales(SaleChannel channel);
    void start_production();

    Quantity inbound_quantity(ModuleId destination_inventory, Product product) const;
    bool plan_input_consumption(
        const FactoryModule& manufacturing,
        const Recipe& recipe,
        std::map<ModuleId, std::map<Product, Quantity>>& plan,
        std::string& detail) const;
    bool plan_output_storage(
        const FactoryModule& manufacturing,
        const Recipe& recipe,
        std::map<ModuleId, std::map<Product, Quantity>>& plan) const;
    void set_blocked(FactoryModule& module, BlockReason reason, std::string detail);
    void lose(CompanyId company, std::string reason);
    void check_victory(const Company& company);
    bool create_shipment(
        std::optional<ModuleId> source_inventory,
        ModuleId destination_inventory,
        Product product,
        Quantity quantity,
        Tick delivery_ticks,
        bool market_purchase,
        Money total_cost,
        Quality quality);

    Tick tick_ = 0;
    GameOutcome outcome_ = GameOutcome::InProgress;
    Money profit_target_ = kVictoryNetProfit;
    CompanyId outcome_company_ = 0;
    std::string outcome_reason_;
    Id next_company_id_ = 1;
    Id next_factory_id_ = 1;
    Id next_module_id_ = 1;
    Id next_recipe_id_ = 1;
    Id next_shipment_id_ = 1;

    std::map<CompanyId, Company> companies_;
    std::map<FactoryId, Factory> factories_;
    std::map<ModuleId, FactoryModule> modules_;
    std::map<RecipeId, Recipe> recipes_;
    std::map<ShipmentId, Shipment> shipments_;
    std::map<std::pair<SaleChannel, Product>, MarketDemandRule> market_demand_;
    std::map<std::pair<SaleChannel, Product>, std::array<Quantity, 3>> demand_fraction_remainders_;
    SimulationStats stats_;
};

} // namespace capitalism::sim
