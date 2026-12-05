// SPDX-License-Identifier: MPL-2.0

#include "capitalism/simulation.hpp"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace capitalism::sim {
namespace {

constexpr std::uint64_t kMaxSerializedEntries = 1'000'000;

template <typename T>
void write_value(std::ostream& out, const T& value)
{
    out << value << ' ';
}

void write_string(std::ostream& out, const std::string& value)
{
    out << std::quoted(value) << ' ';
}

template <typename T>
void read_value(std::istream& in, T& value)
{
    if (!(in >> value)) throw std::runtime_error("invalid or truncated simulation save");
}

std::string read_string(std::istream& in)
{
    std::string value;
    if (!(in >> std::quoted(value))) throw std::runtime_error("invalid string in simulation save");
    return value;
}

std::size_t read_count(std::istream& in)
{
    std::uint64_t value = 0;
    read_value(in, value);
    if (value > kMaxSerializedEntries) throw std::runtime_error("simulation save collection is too large");
    return static_cast<std::size_t>(value);
}

template <typename E>
E read_enum(std::istream& in, unsigned max_value, const char* label)
{
    unsigned value = 0;
    read_value(in, value);
    if (value > max_value) throw std::runtime_error(std::string("invalid ") + label + " in simulation save");
    return static_cast<E>(value);
}

void write_product_quantity_map(std::ostream& out, const std::map<Product, Quantity>& values)
{
    write_value(out, values.size());
    for (const auto& entry : values) {
        write_value(out, static_cast<unsigned>(entry.first));
        write_value(out, entry.second);
    }
}

std::map<Product, Quantity> read_product_quantity_map(std::istream& in, bool allow_zero = false)
{
    std::map<Product, Quantity> values;
    const auto count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        const auto product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
        Quantity quantity = 0;
        read_value(in, quantity);
        if (quantity < 0 || (!allow_zero && quantity == 0) || !values.emplace(product, quantity).second)
            throw std::runtime_error("invalid product quantity map in simulation save");
    }
    return values;
}

void write_module_ids(std::ostream& out, const std::vector<ModuleId>& ids)
{
    write_value(out, ids.size());
    for (const auto id : ids) write_value(out, id);
}

std::vector<ModuleId> read_module_ids(std::istream& in)
{
    std::vector<ModuleId> ids;
    const auto count = read_count(in);
    ids.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        ModuleId id = 0;
        read_value(in, id);
        if (id == 0) throw std::runtime_error("invalid module ID in simulation save");
        ids.push_back(id);
    }
    return ids;
}

void write_nested_quantities(std::ostream& out, const std::map<ModuleId, std::map<Product, Quantity>>& values)
{
    write_value(out, values.size());
    for (const auto& module : values) {
        write_value(out, module.first);
        write_product_quantity_map(out, module.second);
    }
}

std::map<ModuleId, std::map<Product, Quantity>> read_nested_quantities(std::istream& in)
{
    std::map<ModuleId, std::map<Product, Quantity>> values;
    const auto count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        ModuleId id = 0;
        read_value(in, id);
        if (id == 0 || !values.emplace(id, read_product_quantity_map(in)).second)
            throw std::runtime_error("invalid nested quantity map in simulation save");
    }
    return values;
}

void write_nested_costs(std::ostream& out, const std::map<ModuleId, std::map<Product, Money>>& values)
{
    write_value(out, values.size());
    for (const auto& module : values) {
        write_value(out, module.first);
        write_value(out, module.second.size());
        for (const auto& product : module.second) {
            write_value(out, static_cast<unsigned>(product.first));
            write_value(out, product.second);
        }
    }
}

std::map<ModuleId, std::map<Product, Money>> read_nested_costs(std::istream& in)
{
    std::map<ModuleId, std::map<Product, Money>> values;
    const auto count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        ModuleId id = 0;
        read_value(in, id);
        if (id == 0) throw std::runtime_error("invalid module ID in simulation save");
        const auto product_count = read_count(in);
        std::map<Product, Money> products;
        for (std::size_t j = 0; j < product_count; ++j) {
            const auto product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
            Money cost = 0;
            read_value(in, cost);
            if (cost < 0 || !products.emplace(product, cost).second)
                throw std::runtime_error("invalid output cost map in simulation save");
        }
        if (!values.emplace(id, std::move(products)).second)
            throw std::runtime_error("duplicate module in simulation save");
    }
    return values;
}

void write_nested_qualities(std::ostream& out, const std::map<ModuleId, std::map<Product, Quality>>& values)
{
    write_value(out, values.size());
    for (const auto& module : values) {
        write_value(out, module.first); write_value(out, module.second.size());
        for (const auto& product : module.second) {
            write_value(out, static_cast<unsigned>(product.first)); write_value(out, static_cast<unsigned>(product.second));
        }
    }
}

std::map<ModuleId, std::map<Product, Quality>> read_nested_qualities(std::istream& in)
{
    std::map<ModuleId, std::map<Product, Quality>> values;
    const auto count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        ModuleId id = 0; read_value(in, id);
        if (id == 0) throw std::runtime_error("invalid module ID in output quality map");
        const auto product_count = read_count(in);
        std::map<Product, Quality> products;
        for (std::size_t j = 0; j < product_count; ++j) {
            const auto product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
            const auto quality = read_enum<Quality>(in, kMaxProductQuality, "product quality");
            if (!products.emplace(product, quality).second) throw std::runtime_error("duplicate product in output quality map");
        }
        if (!values.emplace(id, std::move(products)).second) throw std::runtime_error("duplicate module in output quality map");
    }
    return values;
}

} // namespace

void Simulation::save(std::ostream& out) const
{
    out << "CAPITALISM_SIM_SAVE " << save_version << '\n';
    write_value(out, tick_);
    write_value(out, next_company_id_); write_value(out, next_factory_id_);
    write_value(out, next_module_id_); write_value(out, next_recipe_id_); write_value(out, next_shipment_id_);

    write_value(out, companies_.size());
    for (const auto& entry : companies_) {
        const auto& value = entry.second;
        write_value(out, value.id); write_string(out, value.name); write_value(out, value.cash);
        write_value(out, value.starting_cash);
        write_value(out, value.revenue); write_value(out, value.operating_expenses);
        write_value(out, value.cost_of_goods_sold); write_value(out, value.units_sold);
        write_value(out, value.labor_skill); write_value(out, value.labor_experience_batches);
    }
    write_value(out, factories_.size());
    for (const auto& entry : factories_) {
        const auto& value = entry.second;
        write_value(out, value.id); write_value(out, value.owner); write_string(out, value.name);
        write_value(out, static_cast<unsigned>(value.cell_capacity));
        write_value(out, static_cast<unsigned>(value.used_cells)); write_module_ids(out, value.modules);
    }
    write_value(out, recipes_.size());
    for (const auto& entry : recipes_) {
        const auto& value = entry.second;
        write_value(out, value.id); write_string(out, value.name);
        write_product_quantity_map(out, value.inputs); write_product_quantity_map(out, value.outputs);
        write_value(out, value.duration_ticks); write_value(out, value.processing_cost);
    }
    write_value(out, modules_.size());
    for (const auto& entry : modules_) {
        const auto& value = entry.second;
        write_value(out, value.id); write_value(out, value.factory_id); write_string(out, value.name);
        write_value(out, static_cast<unsigned>(value.type)); write_value(out, static_cast<unsigned>(value.footprint_cells));
        write_value(out, value.enabled);
        write_value(out, static_cast<bool>(value.inventory));
        if (value.inventory) {
            const auto& inventory = *value.inventory;
            write_value(out, static_cast<unsigned>(inventory.type_));
            write_value(out, inventory.capacity_handling_units_);
            write_value(out, inventory.reserved_capacity_handling_units_);
            write_value(out, inventory.stock_.size());
            for (const auto& stock : inventory.stock_) {
                write_value(out, static_cast<unsigned>(stock.first)); write_value(out, stock.second);
                write_value(out, inventory.stock_value(stock.first));
                write_value(out, static_cast<unsigned>(inventory.quality(stock.first)));
            }
        }
        write_value(out, static_cast<bool>(value.recipe_id)); if (value.recipe_id) write_value(out, *value.recipe_id);
        write_module_ids(out, value.input_inventories); write_module_ids(out, value.output_inventories);
        write_module_ids(out, value.connected_inventories);
        write_value(out, static_cast<bool>(value.market_input));
        if (value.market_input) {
            const auto& rule = *value.market_input;
            write_value(out, rule.destination_inventory); write_value(out, static_cast<unsigned>(rule.product));
            write_value(out, rule.target_stock); write_value(out, rule.max_order_per_tick);
            write_value(out, rule.unit_price); write_value(out, rule.delivery_ticks);
            write_value(out, rule.delivery_cost_per_handling_unit);
            write_value(out, static_cast<unsigned>(rule.quality));
        }
        write_value(out, static_cast<bool>(value.internal_transfer));
        if (value.internal_transfer) {
            const auto& rule = *value.internal_transfer;
            write_module_ids(out, rule.source_inventories); write_value(out, rule.destination_inventory);
            write_product_quantity_map(out, rule.target_stock); write_value(out, rule.max_handling_units_per_tick);
            write_value(out, rule.delivery_ticks); write_value(out, rule.cost_per_handling_unit);
        }
        write_value(out, value.sale_offers.size());
        for (const auto& offer : value.sale_offers) {
            write_value(out, static_cast<unsigned>(offer.first)); write_value(out, offer.second.unit_price);
        }
        write_value(out, value.max_handling_units_per_tick);
        write_value(out, static_cast<bool>(value.active_batch));
        if (value.active_batch) {
            const auto& batch = *value.active_batch;
            write_value(out, batch.recipe_id); write_value(out, batch.start_tick); write_value(out, batch.finish_tick);
            write_nested_quantities(out, batch.output_allocations);
            write_nested_costs(out, batch.output_cost_allocations);
            write_nested_qualities(out, batch.output_quality_allocations);
        }
        write_value(out, static_cast<unsigned>(value.block_reason)); write_string(out, value.block_detail);
    }
    write_value(out, shipments_.size());
    for (const auto& entry : shipments_) {
        const auto& value = entry.second;
        write_value(out, value.id); write_value(out, static_cast<bool>(value.source_inventory));
        if (value.source_inventory) write_value(out, *value.source_inventory);
        write_value(out, value.destination_inventory); write_value(out, static_cast<unsigned>(value.product));
        write_value(out, value.quantity); write_value(out, value.total_cost); write_value(out, static_cast<unsigned>(value.quality)); write_value(out, value.dispatch_tick);
        write_value(out, value.arrival_tick); write_value(out, value.market_purchase);
    }
    write_value(out, market_demand_.size());
    for (const auto& entry : market_demand_) {
        write_value(out, static_cast<unsigned>(entry.first.first)); write_value(out, static_cast<unsigned>(entry.first.second));
        write_value(out, entry.second.units_per_tick); write_value(out, entry.second.reference_price);
        write_value(out, static_cast<unsigned>(entry.second.rich_share_percent));
        write_value(out, static_cast<unsigned>(entry.second.middle_class_share_percent));
        write_value(out, static_cast<unsigned>(entry.second.poor_share_percent));
    }
    write_value(out, demand_fraction_remainders_.size());
    for (const auto& entry : demand_fraction_remainders_) {
        write_value(out, static_cast<unsigned>(entry.first.first));
        write_value(out, static_cast<unsigned>(entry.first.second));
        for (const auto remainder : entry.second) write_value(out, remainder);
    }
    write_value(out, static_cast<unsigned>(outcome_));
    write_value(out, outcome_company_);
    write_string(out, outcome_reason_);
    write_value(out, stats_.units_produced); write_value(out, stats_.units_purchased);
    write_value(out, stats_.units_transferred); write_value(out, stats_.units_sold_b2b);
    write_value(out, stats_.units_sold_b2c); write_value(out, stats_.unfilled_market_demand);
    write_value(out, stats_.market_transport_costs); write_value(out, stats_.internal_transport_costs);
    write_value(out, stats_.units_sold_rich); write_value(out, stats_.units_sold_middle_class);
    write_value(out, stats_.units_sold_poor);
    write_value(out, profit_target_);
    if (!out) throw std::runtime_error("failed to write simulation save");
}

Simulation Simulation::load(std::istream& in)
{
    std::string magic;
    unsigned version = 0;
    if (!(in >> magic >> version) || magic != "CAPITALISM_SIM_SAVE")
        throw std::runtime_error("not a Capitalism simulation save");
    if (version < 1 || version > save_version) throw std::runtime_error("unsupported simulation save version");

    Simulation simulation;
    read_value(in, simulation.tick_);
    read_value(in, simulation.next_company_id_); read_value(in, simulation.next_factory_id_);
    read_value(in, simulation.next_module_id_); read_value(in, simulation.next_recipe_id_); read_value(in, simulation.next_shipment_id_);

    auto count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        Company value;
        read_value(in, value.id); value.name = read_string(in); read_value(in, value.cash);
        if(version>=3)read_value(in,value.starting_cash);
        read_value(in, value.revenue); read_value(in, value.operating_expenses);
        read_value(in, value.cost_of_goods_sold); read_value(in, value.units_sold);
        if (version >= 4) {
            read_value(in, value.labor_skill);
            read_value(in, value.labor_experience_batches);
        }
        if(version<3){
            if(value.revenue>=value.operating_expenses){
                const Money net=value.revenue-value.operating_expenses;
                if(value.cash<net)throw std::runtime_error("cannot infer starting cash in legacy save");
                value.starting_cash=value.cash-net;
            }else{
                const Money loss=value.operating_expenses-value.revenue;
                if(value.cash>std::numeric_limits<Money>::max()-loss)throw std::runtime_error("starting cash overflow in legacy save");
                value.starting_cash=value.cash+loss;
            }
        }
        if (!value.id || value.cash < 0 || value.revenue < 0 || value.operating_expenses < 0 ||
            value.starting_cash < 0 || value.cost_of_goods_sold < 0 || value.units_sold < 0 ||
            !simulation.companies_.emplace(value.id, std::move(value)).second)
            throw std::runtime_error("invalid company in simulation save");
    }
    count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        Factory value;
        unsigned cells = 0, used = 0;
        read_value(in, value.id); read_value(in, value.owner); value.name = read_string(in);
        read_value(in, cells); read_value(in, used);
        if (cells == 0 || cells > kMaxFactoryCells || used > cells)
            throw std::runtime_error("invalid factory cell budget in simulation save");
        value.cell_capacity = static_cast<std::uint8_t>(cells); value.used_cells = static_cast<std::uint8_t>(used);
        value.modules = read_module_ids(in);
        if (!value.id || !simulation.factories_.emplace(value.id, std::move(value)).second)
            throw std::runtime_error("invalid factory in simulation save");
    }
    count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        Recipe value;
        read_value(in, value.id); value.name = read_string(in);
        value.inputs = read_product_quantity_map(in); value.outputs = read_product_quantity_map(in);
        read_value(in, value.duration_ticks); read_value(in, value.processing_cost);
        if (!value.id || value.inputs.empty() || value.outputs.empty() || !value.duration_ticks || value.processing_cost < 0 ||
            !simulation.recipes_.emplace(value.id, std::move(value)).second)
            throw std::runtime_error("invalid recipe in simulation save");
    }
    count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        FactoryModule value;
        unsigned type = 0, footprint = 0;
        read_value(in, value.id); read_value(in, value.factory_id); value.name = read_string(in);
        read_value(in, type); read_value(in, footprint); read_value(in, value.enabled);
        if (type > static_cast<unsigned>(ModuleType::B2CSale) || footprint == 0 || footprint > kMaxFactoryCells)
            throw std::runtime_error("invalid module type or footprint in simulation save");
        value.type = static_cast<ModuleType>(type); value.footprint_cells = static_cast<std::uint8_t>(footprint);
        bool has_value = false; read_value(in, has_value);
        if (has_value) {
            const auto storage = read_enum<StorageType>(in, static_cast<unsigned>(StorageType::Freezer), "storage type");
            Quantity capacity = 0, reserved = 0;
            read_value(in, capacity); read_value(in, reserved);
            if (capacity <= 0 || reserved < 0) throw std::runtime_error("invalid inventory capacity in save");
            Inventory inventory(storage, capacity);
            const auto stocks = read_count(in);
            for (std::size_t j = 0; j < stocks; ++j) {
                const auto product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
                Quantity quantity = 0; Money value_cost = 0; Quality quality = kDefaultProductQuality;
                read_value(in, quantity); read_value(in, value_cost);
                if (version >= 4) quality = read_enum<Quality>(in, kMaxProductQuality, "inventory quality");
                if (quantity <= 0 || !inventory.add_stock(product, quantity, value_cost, quality))
                    throw std::runtime_error("invalid inventory stock in simulation save");
            }
            if (!inventory.reserve_capacity(reserved)) throw std::runtime_error("invalid inventory reservation in save");
            value.inventory.emplace(std::move(inventory));
        }
        read_value(in, has_value); if (has_value) { RecipeId id = 0; read_value(in, id); value.recipe_id = id; }
        value.input_inventories = read_module_ids(in); value.output_inventories = read_module_ids(in);
        value.connected_inventories = read_module_ids(in);
        read_value(in, has_value);
        if (has_value) {
            MarketInputRule rule;
            read_value(in, rule.destination_inventory); rule.product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
            read_value(in, rule.target_stock); read_value(in, rule.max_order_per_tick); read_value(in, rule.unit_price);
            read_value(in, rule.delivery_ticks); read_value(in, rule.delivery_cost_per_handling_unit);
            if (version >= 4) rule.quality = read_enum<Quality>(in, kMaxProductQuality, "market input quality");
            value.market_input = rule;
        }
        read_value(in, has_value);
        if (has_value) {
            InternalTransferRule rule;
            rule.source_inventories = read_module_ids(in); read_value(in, rule.destination_inventory);
            rule.target_stock = read_product_quantity_map(in, true); read_value(in, rule.max_handling_units_per_tick);
            read_value(in, rule.delivery_ticks); read_value(in, rule.cost_per_handling_unit);
            value.internal_transfer = std::move(rule);
        }
        const auto offers = read_count(in);
        for (std::size_t j = 0; j < offers; ++j) {
            const auto product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
            SaleOffer offer; read_value(in, offer.unit_price);
            if (!value.sale_offers.emplace(product, offer).second) throw std::runtime_error("duplicate sale offer in save");
        }
        read_value(in, value.max_handling_units_per_tick);
        read_value(in, has_value);
        if (has_value) {
            ProductionBatch batch;
            read_value(in, batch.recipe_id); read_value(in, batch.start_tick); read_value(in, batch.finish_tick);
            batch.output_allocations = read_nested_quantities(in);
            batch.output_cost_allocations = read_nested_costs(in);
            if (version >= 4) batch.output_quality_allocations = read_nested_qualities(in);
            else for (const auto& allocation : batch.output_allocations)
                for (const auto& product : allocation.second) batch.output_quality_allocations[allocation.first][product.first] = kDefaultProductQuality;
            value.active_batch = std::move(batch);
        }
        value.block_reason = read_enum<BlockReason>(in, static_cast<unsigned>(BlockReason::ThroughputLimit), "block reason");
        value.block_detail = read_string(in);
        if (!value.id || !simulation.modules_.emplace(value.id, std::move(value)).second)
            throw std::runtime_error("invalid module in simulation save");
    }
    count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        Shipment value;
        bool has_source = false;
        read_value(in, value.id); read_value(in, has_source);
        if (has_source) { ModuleId source = 0; read_value(in, source); value.source_inventory = source; }
        read_value(in, value.destination_inventory); value.product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
        read_value(in, value.quantity); read_value(in, value.total_cost);
        if (version >= 4) value.quality = read_enum<Quality>(in, kMaxProductQuality, "shipment quality");
        read_value(in, value.dispatch_tick);
        read_value(in, value.arrival_tick); read_value(in, value.market_purchase);
        if (!value.id || value.quantity <= 0 || value.total_cost < 0 || value.arrival_tick < value.dispatch_tick ||
            !simulation.shipments_.emplace(value.id, std::move(value)).second)
            throw std::runtime_error("invalid shipment in simulation save");
    }
    count = read_count(in);
    for (std::size_t i = 0; i < count; ++i) {
        MarketDemandRule rule;
        rule.channel = read_enum<SaleChannel>(in, static_cast<unsigned>(SaleChannel::B2C), "sale channel");
        rule.product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
        read_value(in, rule.units_per_tick); read_value(in, rule.reference_price);
        if (version >= 5) {
            unsigned rich = 0, middle = 0, poor = 0;
            read_value(in, rich); read_value(in, middle); read_value(in, poor);
            if (rich > 100 || middle > 100 || poor > 100 || rich + middle + poor != 100)
                throw std::runtime_error("invalid demographic shares in simulation save");
            rule.rich_share_percent = static_cast<std::uint8_t>(rich);
            rule.middle_class_share_percent = static_cast<std::uint8_t>(middle);
            rule.poor_share_percent = static_cast<std::uint8_t>(poor);
        }
        if (rule.units_per_tick < 0 || rule.units_per_tick > kMaxMarketDemandPerTick || rule.reference_price < 0 ||
            rule.reference_price > kMaxMarketPrice || !simulation.market_demand_.emplace(std::make_pair(rule.channel, rule.product), rule).second)
            throw std::runtime_error("invalid market demand in simulation save");
    }
    if (version >= 2) {
        count = read_count(in);
        for (std::size_t i = 0; i < count; ++i) {
            const auto channel = read_enum<SaleChannel>(in, static_cast<unsigned>(SaleChannel::B2C), "sale channel");
            const auto product = read_enum<Product>(in, static_cast<unsigned>(Product::FrozenFish), "product");
            std::array<Quantity, 3> remainders{};
            if (version >= 5) {
                for (auto& remainder : remainders) read_value(in, remainder);
            } else read_value(in, remainders[0]);
            const auto key = std::make_pair(channel, product);
            const Quantity credit_sum=remainders[0]+remainders[1]+remainders[2];
            if (std::any_of(remainders.begin(), remainders.end(), [](Quantity remainder) {
                    return remainder <= -kDemandFractionScale || remainder >= kDemandFractionScale;
                }) || credit_sum < 0 || credit_sum >= kDemandFractionScale || !simulation.market_demand_.count(key) ||
                !simulation.demand_fraction_remainders_.emplace(key, remainders).second)
                throw std::runtime_error("invalid fractional demand state in simulation save");
        }
    }
    if(version>=3){
        simulation.outcome_=read_enum<GameOutcome>(in,static_cast<unsigned>(GameOutcome::Lost),"game outcome");
        read_value(in,simulation.outcome_company_);
        simulation.outcome_reason_=read_string(in);
        if((simulation.outcome_==GameOutcome::InProgress&&
            (simulation.outcome_company_!=0||!simulation.outcome_reason_.empty()))||
           (simulation.outcome_!=GameOutcome::InProgress&&
            (!simulation.companies_.count(simulation.outcome_company_)||simulation.outcome_reason_.empty())))
            throw std::runtime_error("invalid game outcome in simulation save");
    }
    read_value(in, simulation.stats_.units_produced); read_value(in, simulation.stats_.units_purchased);
    read_value(in, simulation.stats_.units_transferred); read_value(in, simulation.stats_.units_sold_b2b);
    read_value(in, simulation.stats_.units_sold_b2c); read_value(in, simulation.stats_.unfilled_market_demand);
    read_value(in, simulation.stats_.market_transport_costs); read_value(in, simulation.stats_.internal_transport_costs);
    if (version >= 5) {
        read_value(in, simulation.stats_.units_sold_rich);
        read_value(in, simulation.stats_.units_sold_middle_class);
        read_value(in, simulation.stats_.units_sold_poor);
    }

    if (version >= 6) {
        read_value(in, simulation.profit_target_);
        if (simulation.profit_target_ <= 0) throw std::runtime_error("invalid profit target in simulation save");
    }
    in >> std::ws;
    if (in.peek() != std::char_traits<char>::eof()) throw std::runtime_error("trailing data in simulation save");

    if ((!simulation.companies_.empty() && simulation.next_company_id_ <= simulation.companies_.rbegin()->first) ||
        (!simulation.factories_.empty() && simulation.next_factory_id_ <= simulation.factories_.rbegin()->first) ||
        (!simulation.modules_.empty() && simulation.next_module_id_ <= simulation.modules_.rbegin()->first) ||
        (!simulation.recipes_.empty() && simulation.next_recipe_id_ <= simulation.recipes_.rbegin()->first) ||
        (!simulation.shipments_.empty() && simulation.next_shipment_id_ <= simulation.shipments_.rbegin()->first))
        throw std::runtime_error("next ID counters are inconsistent in simulation save");

    std::set<ModuleId> registered_modules;
    for (const auto& factory : simulation.factories_) {
        if (!simulation.companies_.count(factory.second.owner) || factory.second.modules.size() != factory.second.used_cells)
            throw std::runtime_error("factory ownership or module count is inconsistent in save");
        for (const auto id : factory.second.modules) {
            const auto module = simulation.modules_.find(id);
            if (module == simulation.modules_.end() || module->second.factory_id != factory.first || !registered_modules.insert(id).second)
                throw std::runtime_error("factory module reference is invalid in save");
        }
    }
    if (registered_modules.size() != simulation.modules_.size()) throw std::runtime_error("orphan module in simulation save");

    std::map<ModuleId, Quantity> reserved_by_activity;
    for (const auto& module : simulation.modules_) if (module.second.inventory) reserved_by_activity[module.first] = 0;
    auto add_reservation = [&](ModuleId id, Product product, Quantity quantity) {
        auto found = reserved_by_activity.find(id);
        const Quantity unit = product_definition(product).handling_units;
        if (found == reserved_by_activity.end() || quantity <= 0 || quantity > std::numeric_limits<Quantity>::max() / unit)
            throw std::runtime_error("invalid inventory reservation reference in simulation save");
        const Quantity amount = quantity * unit;
        if (found->second > std::numeric_limits<Quantity>::max() - amount)
            throw std::runtime_error("inventory reservation overflow in simulation save");
        found->second += amount;
    };
    for (const auto& module : simulation.modules_) {
        const auto& value = module.second;
        if (!simulation.factories_.count(value.factory_id)) throw std::runtime_error("module factory reference is invalid in save");
        if (value.inventory.has_value() != (value.type == ModuleType::Inventory))
            throw std::runtime_error("module inventory/type mismatch in simulation save");
        auto validate_local_inventory = [&](ModuleId id) {
            const auto target = simulation.modules_.find(id);
            if (target == simulation.modules_.end() || target->second.factory_id != value.factory_id || !target->second.inventory)
                throw std::runtime_error("invalid module inventory connection in simulation save");
        };
        for (const auto id : value.input_inventories) validate_local_inventory(id);
        for (const auto id : value.output_inventories) validate_local_inventory(id);
        for (const auto id : value.connected_inventories) validate_local_inventory(id);
        if (module.second.recipe_id && !simulation.recipes_.count(*module.second.recipe_id)) throw std::runtime_error("module recipe reference is invalid in save");
        if (module.second.active_batch && !simulation.recipes_.count(module.second.active_batch->recipe_id)) throw std::runtime_error("batch recipe reference is invalid in save");
        if (value.market_input) {
            const auto& rule = *value.market_input;
            validate_local_inventory(rule.destination_inventory);
            if (value.type != ModuleType::MarketInput || rule.target_stock < 0 || rule.max_order_per_tick <= 0 || rule.unit_price < 0 ||
                rule.unit_price > kMaxMarketPrice || !rule.delivery_ticks || rule.delivery_cost_per_handling_unit < 0 ||
                rule.delivery_cost_per_handling_unit > kMaxMarketPrice ||
                !simulation.modules_.at(rule.destination_inventory).inventory->accepts(rule.product))
                throw std::runtime_error("invalid market input rule in simulation save");
        }
        if (value.internal_transfer) {
            const auto& rule = *value.internal_transfer;
            if (value.type != ModuleType::InternalSale || rule.source_inventories.empty() || rule.target_stock.empty() ||
                rule.max_handling_units_per_tick <= 0 || !rule.delivery_ticks || rule.cost_per_handling_unit < 0 ||
                rule.cost_per_handling_unit > kMaxMarketPrice)
                throw std::runtime_error("invalid internal transfer rule in simulation save");
            const auto destination_inventory = simulation.modules_.find(rule.destination_inventory);
            if (destination_inventory == simulation.modules_.end() || !destination_inventory->second.inventory)
                throw std::runtime_error("invalid internal transfer destination in simulation save");
            const auto destination_factory = simulation.modules_.at(rule.destination_inventory).factory_id;
            if (destination_factory == value.factory_id ||
                simulation.factories_.at(destination_factory).owner != simulation.factories_.at(value.factory_id).owner)
                throw std::runtime_error("internal transfer ownership is invalid in simulation save");
            for (const auto source : rule.source_inventories) validate_local_inventory(source);
            for (const auto& target : rule.target_stock)
                if (target.second < 0 || !destination_inventory->second.inventory->accepts(target.first))
                    throw std::runtime_error("invalid internal transfer target in simulation save");
        }
        if (!value.sale_offers.empty() && value.type != ModuleType::B2BSale && value.type != ModuleType::B2CSale)
            throw std::runtime_error("sale offer is attached to a non-sale module in simulation save");
        for (const auto& offer : value.sale_offers)
            if (offer.second.unit_price < 0 || offer.second.unit_price > kMaxMarketPrice)
                throw std::runtime_error("invalid sale price in simulation save");
        if (value.active_batch) {
            const auto& batch = *value.active_batch;
            if (value.type != ModuleType::Manufacturing || batch.finish_tick <= batch.start_tick || batch.start_tick > simulation.tick_)
                throw std::runtime_error("invalid active batch timing in simulation save");
            for (const auto& allocation : batch.output_allocations) {
                if (std::find(value.output_inventories.begin(), value.output_inventories.end(), allocation.first) == value.output_inventories.end())
                    throw std::runtime_error("batch output is not connected in simulation save");
                for (const auto& product : allocation.second) add_reservation(allocation.first, product.first, product.second);
            }
            for (const auto& allocation : batch.output_quality_allocations) {
                if (std::find(value.output_inventories.begin(), value.output_inventories.end(), allocation.first) == value.output_inventories.end())
                    throw std::runtime_error("batch quality is not connected in simulation save");
                for (const auto& product : allocation.second)
                    if (!batch.output_allocations.count(allocation.first) || !batch.output_allocations.at(allocation.first).count(product.first))
                        throw std::runtime_error("batch quality has no corresponding output in simulation save");
            }
            for (const auto& allocation : batch.output_allocations)
                for (const auto& product : allocation.second)
                    if (!batch.output_quality_allocations.count(allocation.first) || !batch.output_quality_allocations.at(allocation.first).count(product.first))
                        throw std::runtime_error("batch output has no quality in simulation save");
        }
    }
    for (const auto& shipment : simulation.shipments_) {
        const auto& value = shipment.second;
        if (value.arrival_tick <= value.dispatch_tick || value.dispatch_tick > simulation.tick_ ||
            !simulation.modules_.count(value.destination_inventory) || !simulation.modules_.at(value.destination_inventory).inventory)
            throw std::runtime_error("shipment destination or timing is invalid in save");
        if (value.source_inventory && (!simulation.modules_.count(*value.source_inventory) ||
            !simulation.modules_.at(*value.source_inventory).inventory))
            throw std::runtime_error("shipment source is invalid in save");
        if (value.market_purchase == value.source_inventory.has_value())
            throw std::runtime_error("shipment source and market flag are inconsistent in save");
        add_reservation(value.destination_inventory, value.product, value.quantity);
    }
    for (const auto& entry : reserved_by_activity)
        if (simulation.modules_.at(entry.first).inventory->reserved_capacity() != entry.second)
            throw std::runtime_error("inventory reservation total does not match active work in save");
    return simulation;
}

} // namespace capitalism::sim
