// SPDX-License-Identifier: MPL-2.0

#include "capitalism/simulation.hpp"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace capitalism::sim {
namespace {
std::string hash_text(const std::string& text)
{
    std::uint64_t hash = 1469598103934665603ULL;
    for (unsigned char c : text) { hash ^= c; hash *= 1099511628211ULL; }
    std::ostringstream out; out << std::hex << std::setw(16) << std::setfill('0') << hash;
    return out.str();
}
void append_string(std::ostringstream& out,std::string_view value)
{
    out<<value.size()<<':';out.write(value.data(),static_cast<std::streamsize>(value.size()));out<<';';
}
}

const ProductDefinition& product_definition(Product product)
{
    static const ProductDefinition definitions[] = {
        {Product::Logs,"Logs",StorageType::Generic,2}, {Product::Boards,"Boards",StorageType::Generic,2},
        {Product::Beams,"Beams",StorageType::Generic,3}, {Product::Cotton,"Cotton",StorageType::Generic,1},
        {Product::Textile,"Textile",StorageType::Generic,2}, {Product::Chairs,"Chairs",StorageType::Generic,5},
        {Product::Milk,"Milk",StorageType::Liquid,2}, {Product::FrozenFish,"Frozen fish",StorageType::Freezer,2},
        {Product::Tables,"Tables",StorageType::Generic,5}
    };
    return definitions[static_cast<unsigned>(product)];
}
std::string_view product_name(Product p) { return product_definition(p).name; }
std::string_view storage_type_name(StorageType t)
{
    switch(t) { case StorageType::Generic:return "Generic"; case StorageType::Liquid:return "Liquid"; case StorageType::Freezer:return "Freezer"; }
    return "Unknown";
}
std::string_view module_type_name(ModuleType t)
{
    switch(t) { case ModuleType::MarketInput:return "Market input"; case ModuleType::Manufacturing:return "Manufacturing"; case ModuleType::Inventory:return "Inventory"; case ModuleType::B2BSale:return "B2B sales"; case ModuleType::InternalSale:return "Internal transfer"; case ModuleType::B2CSale:return "B2C sales"; }
    return "Unknown";
}
std::string_view block_reason_name(BlockReason r)
{
    switch(r) { case BlockReason::None:return "Ready"; case BlockReason::Disabled:return "Disabled"; case BlockReason::ActiveBatch:return "Active batch"; case BlockReason::MissingInput:return "Missing input"; case BlockReason::OutputStorageFull:return "Output storage full"; case BlockReason::InsufficientCash:return "Insufficient cash"; case BlockReason::CostOverflow:return "Cost overflow"; case BlockReason::NoDemand:return "No demand"; case BlockReason::MissingStock:return "Missing stock"; case BlockReason::WaitingForDelivery:return "Waiting for delivery"; case BlockReason::TargetStockReached:return "Target stock reached"; case BlockReason::DestinationStorageFull:return "Destination storage full"; case BlockReason::ThroughputLimit:return "Throughput limit"; }
    return "Unknown";
}
std::string_view game_outcome_name(GameOutcome outcome)
{
    switch (outcome) {
    case GameOutcome::InProgress: return "in_progress";
    case GameOutcome::Won: return "won";
    case GameOutcome::Lost: return "lost";
    }
    return "unknown";
}

std::string format_dollars(Money cents)
{
    auto dollars = cents / kCentsPerDollar;
    auto remainder = cents % kCentsPerDollar;
    if (dollars < 0) dollars = -dollars;
    if (remainder < 0) remainder = -remainder;
    return std::string(cents < 0 ? "-$" : "$") + std::to_string(dollars) +
        (remainder < 10 ? ".0" : ".") + std::to_string(remainder);
}

CompanyId Simulation::create_company(std::string name, Money cash)
{
    if (cash < 0) throw std::invalid_argument("starting cash cannot be negative");
    const auto id = next_company_id_++;
    Company value{id,std::move(name),cash};
    value.starting_cash=cash;
    companies_.emplace(id,std::move(value));
    return id;
}
FactoryId Simulation::create_factory(std::string name, CompanyId owner, std::uint8_t cells)
{
    if (!companies_.count(owner) || cells == 0 || cells > kMaxFactoryCells) throw std::invalid_argument("invalid factory owner or cell capacity");
    const auto id = next_factory_id_++; Factory value; value.id=id;value.owner=owner;value.name=std::move(name);value.cell_capacity=cells;factories_.emplace(id,std::move(value)); return id;
}
RecipeId Simulation::create_recipe(std::string name, std::map<Product,Quantity> inputs,
    std::map<Product,Quantity> outputs, Tick duration, Money cost)
{
    if (inputs.empty() || outputs.empty() || duration == 0 || cost < 0) throw std::invalid_argument("invalid recipe");
    for (const auto& x:inputs) if (x.second<=0) throw std::invalid_argument("recipe quantities must be positive");
    for (const auto& x:outputs) if (x.second<=0) throw std::invalid_argument("recipe quantities must be positive");
    auto id=next_recipe_id_++; recipes_.emplace(id,Recipe{id,std::move(name),std::move(inputs),std::move(outputs),duration,cost}); return id;
}
ModuleId Simulation::add_module(FactoryId fid, std::string name, ModuleType type)
{
    auto fit=factories_.find(fid); if(fit==factories_.end()) throw std::invalid_argument("unknown factory");
    if (fit->second.used_cells >= fit->second.cell_capacity) throw std::invalid_argument("factory cell budget exceeded");
    auto id=next_module_id_++; FactoryModule m; m.id=id;m.factory_id=fid;m.name=std::move(name);m.type=type;
    modules_.emplace(id,std::move(m));fit->second.modules.push_back(id);++fit->second.used_cells;return id;
}
void Simulation::validate_inventory_connections(FactoryId fid,const std::vector<ModuleId>& ids) const
{
    if(ids.empty()) throw std::invalid_argument("at least one inventory connection is required");
    for(std::size_t i=0;i<ids.size();++i) {
        auto it=modules_.find(ids[i]);
        if(it==modules_.end()||it->second.factory_id!=fid||!it->second.inventory)
            throw std::invalid_argument("inventory connection must target an inventory in this factory");
        if(std::find(ids.begin(),ids.begin()+static_cast<std::ptrdiff_t>(i),ids[i])!=ids.begin()+static_cast<std::ptrdiff_t>(i))
            throw std::invalid_argument("duplicate inventory connections are not allowed");
    }
}
ModuleId Simulation::add_inventory_cell(FactoryId f,std::string n,StorageType type,Quantity cap)
{ Inventory inventory(type,cap);auto id=add_module(f,std::move(n),ModuleType::Inventory);modules_.at(id).inventory.emplace(std::move(inventory));return id; }
ModuleId Simulation::add_market_input_cell(FactoryId f,std::string n,ModuleId inv,Product p,Quantity target,Quantity order,Money price,Tick delay,Money delivery_cost,Quality quality)
{
    if(!modules_.count(inv)||modules_.at(inv).factory_id!=f||!modules_.at(inv).inventory||!modules_.at(inv).inventory->accepts(p)||target<0||order<=0||price<0||price>kMaxMarketPrice||delay==0||delivery_cost<0||delivery_cost>kMaxMarketPrice||quality>kMaxProductQuality)throw std::invalid_argument("invalid market input configuration");
    auto id=add_module(f,std::move(n),ModuleType::MarketInput);modules_.at(id).market_input=MarketInputRule{inv,p,target,order,price,delay,delivery_cost,quality};return id;
}
ModuleId Simulation::add_manufacturing_cell(FactoryId f,std::string n,RecipeId rid,std::vector<ModuleId> ins,std::vector<ModuleId> outs)
{
    validate_inventory_connections(f,ins);validate_inventory_connections(f,outs);if(!recipes_.count(rid))throw std::invalid_argument("unknown recipe");
    auto id=add_module(f,std::move(n),ModuleType::Manufacturing);auto& m=modules_.at(id);
    m.recipe_id=rid;m.input_inventories=std::move(ins);m.output_inventories=std::move(outs);return id;
}
ModuleId Simulation::add_sales_cell(FactoryId f,std::string n,SaleChannel channel,std::vector<ModuleId> inventories,std::map<Product,SaleOffer> offers,Quantity throughput)
{
    auto type=channel==SaleChannel::B2B?ModuleType::B2BSale:ModuleType::B2CSale;
    validate_inventory_connections(f,inventories);if(inventories.size()>kMaxSaleInventoryConnections||offers.empty()||throughput<=0)throw std::invalid_argument("sales cell requires 1-2 inventories, offers and positive throughput");
    for(const auto& o:offers)if(o.second.unit_price<0||o.second.unit_price>kMaxMarketPrice)throw std::invalid_argument("sale price is outside supported range");
    auto id=add_module(f,std::move(n),type);auto& m=modules_.at(id);
    m.connected_inventories=std::move(inventories);m.sale_offers=std::move(offers);m.max_handling_units_per_tick=throughput;return id;
}
ModuleId Simulation::add_internal_transfer_cell(FactoryId f,std::string n,InternalTransferRule rule)
{
    if(!factories_.count(f)||rule.source_inventories.empty()||rule.source_inventories.size()>kMaxSaleInventoryConnections||rule.target_stock.empty()||rule.max_handling_units_per_tick<=0||rule.delivery_ticks==0||rule.cost_per_handling_unit<0||rule.cost_per_handling_unit>kMaxMarketPrice||!modules_.count(rule.destination_inventory)||!modules_.at(rule.destination_inventory).inventory)throw std::invalid_argument("internal transfer needs 1-2 sources, targets, valid throughput/destination and nonnegative cost");
    const auto owner=factories_.at(f).owner;const auto destination_factory=modules_.at(rule.destination_inventory).factory_id;
    if(factories_.at(destination_factory).owner!=owner||destination_factory==f)throw std::invalid_argument("internal transfers must connect distinct factories in one company");
    for(const auto& target:rule.target_stock)if(target.second<0||!modules_.at(rule.destination_inventory).inventory->accepts(target.first))throw std::invalid_argument("transfer target must be nonnegative and compatible with destination storage");
    for(std::size_t i=0;i<rule.source_inventories.size();++i){auto source=rule.source_inventories[i];if(!modules_.count(source)||modules_.at(source).factory_id!=f||!modules_.at(source).inventory)throw std::invalid_argument("transfer source must be a local inventory");if(std::find(rule.source_inventories.begin(),rule.source_inventories.begin()+static_cast<std::ptrdiff_t>(i),source)!=rule.source_inventories.begin()+static_cast<std::ptrdiff_t>(i))throw std::invalid_argument("duplicate transfer sources are not allowed");}
    auto id=add_module(f,std::move(n),ModuleType::InternalSale);modules_.at(id).internal_transfer=std::move(rule);return id;
}
void Simulation::set_market_demand(MarketDemandRule r){if(r.units_per_tick<0||r.units_per_tick>kMaxMarketDemandPerTick||r.reference_price<0||r.reference_price>kMaxMarketPrice||static_cast<unsigned>(r.rich_share_percent)+r.middle_class_share_percent+r.poor_share_percent!=100)throw std::invalid_argument("invalid demand rule or demographic shares (must total 100%)");market_demand_[{r.channel,r.product}]=r;}
bool Simulation::set_manufacturing_recipe(ModuleId id,RecipeId recipe)
{
    auto module=modules_.find(id);
    if(outcome_!=GameOutcome::InProgress||module==modules_.end()||module->second.type!=ModuleType::Manufacturing||!recipes_.count(recipe)||module->second.active_batch)return false;
    module->second.recipe_id=recipe;
    module->second.block_reason=BlockReason::None;
    module->second.block_detail.clear();
    return true;
}
bool Simulation::set_sale_price(ModuleId id,Product p,Money price){auto it=modules_.find(id);if(outcome_!=GameOutcome::InProgress||it==modules_.end()||price<0||price>kMaxMarketPrice||!it->second.sale_offers.count(p))return false;it->second.sale_offers[p].unit_price=price;return true;}
bool Simulation::set_module_enabled(ModuleId id,bool enabled){auto it=modules_.find(id);if(outcome_!=GameOutcome::InProgress||it==modules_.end())return false;it->second.enabled=enabled;return true;}
bool Simulation::train_labor(CompanyId id,std::uint64_t points)
{
    auto found=companies_.find(id);
    if(outcome_!=GameOutcome::InProgress||found==companies_.end()||points==0||
       points>std::numeric_limits<std::uint64_t>::max()-found->second.labor_skill||
       points>static_cast<std::uint64_t>(std::numeric_limits<Money>::max()/kLaborTrainingCostPerSkillPoint))return false;
    const Money cost=static_cast<Money>(points)*kLaborTrainingCostPerSkillPoint;
    if(found->second.operating_expenses>std::numeric_limits<Money>::max()-cost)return false;
    if(found->second.cash<cost){
        lose(id,"could not afford labor training (needed "+std::to_string(cost)+
            ", had "+std::to_string(found->second.cash)+")");
        return false;
    }
    found->second.cash-=cost;
    found->second.operating_expenses+=cost;
    found->second.labor_skill+=points;
    return true;
}
std::optional<std::pair<FactoryId,FactoryId>> Simulation::build_chair_factory(CompanyId company_id,RecipeId recipe_id)
{
    const auto company=companies_.find(company_id);
    const auto recipe=recipes_.find(recipe_id);
    const auto demand=market_demand_.find({SaleChannel::B2C,Product::Chairs});
    if(outcome_!=GameOutcome::InProgress||company==companies_.end()||recipe==recipes_.end()||
       demand==market_demand_.end()||recipe->second.outputs.size()!=1||
       recipe->second.outputs.begin()->first!=Product::Chairs||recipe->second.outputs.begin()->second!=1||
       recipe->second.inputs.size()!=2||!recipe->second.inputs.count(Product::Beams)||
       !recipe->second.inputs.count(Product::Textile)||
       recipe->second.inputs.at(Product::Beams)>10||recipe->second.inputs.at(Product::Textile)>10)
        return std::nullopt;
    if(company->second.cash<kFactoryConstructionCost+kFactoryMinimumCashReserve||
       company->second.operating_expenses>std::numeric_limits<Money>::max()-kFactoryConstructionCost)
        return std::nullopt;

    const auto cells=static_cast<std::uint8_t>(recipe->second.inputs.size()+4);
    std::size_t owned_factories=0;
    for(const auto& entry:factories_)if(entry.second.owner==company_id)++owned_factories;
    const auto factory_id=create_factory(company->second.name+" Factory "+std::to_string(owned_factories+1),company_id,cells);
    const auto inventory_id=add_inventory_cell(factory_id,"Factory inventory",StorageType::Generic,100);
    for(const auto& input:recipe->second.inputs){
        const Money market_price=input.first==Product::Beams?32:16;
        add_market_input_cell(factory_id,"Buy "+std::string(product_name(input.first)),inventory_id,input.first,
            input.second*10,input.second*3,market_price,1);
    }
    add_manufacturing_cell(factory_id,"Chair line 1",recipe_id,{inventory_id},{inventory_id});
    add_manufacturing_cell(factory_id,"Chair line 2",recipe_id,{inventory_id},{inventory_id});
    const auto store_id=create_factory(company->second.name+" Furniture Store "+std::to_string(owned_factories+1),company_id,3);
    const auto store_inventory=add_inventory_cell(store_id,"Retail chair stock",StorageType::Generic,50);
    add_internal_transfer_cell(factory_id,"Supply company store",{{inventory_id},store_inventory,{{Product::Chairs,10}},5,1,0});
    add_sales_cell(store_id,"Chair retail sales",SaleChannel::B2C,{store_inventory},
        {{Product::Chairs,{demand->second.reference_price}}},5);
    auto& owner=companies_.at(company_id);
    owner.cash-=kFactoryConstructionCost;
    owner.operating_expenses+=kFactoryConstructionCost;
    return std::make_pair(factory_id,store_id);
}

std::optional<ModuleId> Simulation::add_table_line(ModuleId transfer_id, ModuleId retail_id)
{
    const auto transfer = modules_.find(transfer_id);
    const auto retail = modules_.find(retail_id);
    const auto key = std::make_pair(SaleChannel::B2C, Product::Tables);
    if (outcome_ != GameOutcome::InProgress || market_demand_.count(key) ||
        transfer == modules_.end() || !transfer->second.internal_transfer ||
        retail == modules_.end() || retail->second.type != ModuleType::B2CSale ||
        !retail->second.sale_offers.count(Product::Chairs) || retail->second.sale_offers.count(Product::Tables))
        return std::nullopt;

    auto& route = *transfer->second.internal_transfer;
    const auto& factory = factories_.at(transfer->second.factory_id);
    const auto& store = retail->second;
    auto& destination = modules_.at(route.destination_inventory);
    const Quantity table_size = product_definition(Product::Tables).handling_units;
    if (factory.used_cells >= factory.cell_capacity || route.source_inventories.size() != 1 ||
        !route.target_stock.count(Product::Chairs) || route.target_stock.count(Product::Tables) ||
        route.max_handling_units_per_tick < table_size || store.max_handling_units_per_tick < table_size ||
        std::find(store.connected_inventories.begin(), store.connected_inventories.end(),
            route.destination_inventory) == store.connected_inventories.end() ||
        !destination.inventory->accepts(Product::Tables) || destination.inventory->capacity() < table_size)
        return std::nullopt;

    const auto stock_id = route.source_inventories.front();
    const auto& stock = *modules_.at(stock_id).inventory;
    const Quantity beams_per_table = 2;
    if (!stock.accepts(Product::Beams) || stock.capacity() <
        std::max(table_size, beams_per_table * product_definition(Product::Beams).handling_units))
        return std::nullopt;

    constexpr Money reference_price = 240;
    const auto recipe = create_recipe("Assemble table", {{Product::Beams, beams_per_table}},
        {{Product::Tables, 1}}, 6, 20);
    const auto line = add_manufacturing_cell(factory.id, "Table production", recipe, {stock_id}, {stock_id});
    route.target_stock.emplace(Product::Tables, 4);
    destination.name = "Retail furniture inventory";
    retail->second.name = "Local furniture sales";
    retail->second.sale_offers.emplace(Product::Tables, SaleOffer{reference_price});
    set_market_demand({SaleChannel::B2C, Product::Tables, 1, reference_price});
    return line;
}

Tick Simulation::tick()const{return tick_;}
GameOutcome Simulation::outcome()const{return outcome_;}
CompanyId Simulation::outcome_company()const{return outcome_company_;}
const std::string& Simulation::outcome_reason()const{return outcome_reason_;}
Money Simulation::profit_target() const { return profit_target_; }

std::string Simulation::outcome_message() const
{
    if (outcome_ == GameOutcome::Won)
        return "earned at least " + format_dollars(profit_target_) + " net profit";
    if (outcome_ == GameOutcome::Lost)
        return outcome_reason_ + " (amounts in cents)";
    return outcome_reason_;
}
const SimulationStats& Simulation::stats()const{return stats_;}
const std::map<CompanyId,Company>& Simulation::companies()const{return companies_;} const std::map<FactoryId,Factory>& Simulation::factories()const{return factories_;}
const std::map<ModuleId,FactoryModule>& Simulation::modules()const{return modules_;} const std::map<RecipeId,Recipe>& Simulation::recipes()const{return recipes_;} const std::map<ShipmentId,Shipment>& Simulation::shipments()const{return shipments_;}
const std::map<std::pair<SaleChannel,Product>,MarketDemandRule>& Simulation::market_demand_rules()const{return market_demand_;}
const Company& Simulation::company(CompanyId id)const{return companies_.at(id);} const Factory& Simulation::factory(FactoryId id)const{return factories_.at(id);}
const FactoryModule& Simulation::module(ModuleId id)const{return modules_.at(id);} const Inventory& Simulation::inventory(ModuleId id)const{return *modules_.at(id).inventory;}

// Phase order is gameplay-visible: arrivals can feed production this tick, but
// batches started at the end cannot complete until a later tick.
void Simulation::step()
{
    if(outcome_!=GameOutcome::InProgress)return;
    ++tick_;
    process_arrivals();
    complete_production();
    process_market_inputs(); if(outcome_!=GameOutcome::InProgress)return;
    process_internal_transfers(); if(outcome_!=GameOutcome::InProgress)return;
    process_sales(SaleChannel::B2B); if(outcome_!=GameOutcome::InProgress)return;
    process_sales(SaleChannel::B2C); if(outcome_!=GameOutcome::InProgress)return;
    start_production();
}
void Simulation::run(Tick n){while(n--&&outcome_==GameOutcome::InProgress)step();}
void Simulation::set_blocked(FactoryModule& m,BlockReason r,std::string d){m.block_reason=r;m.block_detail=std::move(d);}
void Simulation::lose(CompanyId company,std::string reason)
{
    if(outcome_!=GameOutcome::InProgress)return;
    outcome_=GameOutcome::Lost;
    outcome_company_=company;
    outcome_reason_=std::move(reason);
}
void Simulation::check_victory(const Company& company)
{
    if(outcome_==GameOutcome::InProgress&&company.cash>=company.starting_cash&&
       company.cash-company.starting_cash>=profit_target_){
        outcome_=GameOutcome::Won;
        outcome_company_=company.id;
        // Match the persisted reason in old runs so their replay hashes stay stable.
        outcome_reason_ = profit_target_ == kVictoryNetProfit ?
            "earned at least $1,000,000 net profit" : outcome_message();
    }
}
Quantity Simulation::inbound_quantity(ModuleId dest,Product p)const{Quantity q=0;for(const auto& x:shipments_)if(x.second.destination_inventory==dest&&x.second.product==p)q+=x.second.quantity;return q;}
bool Simulation::create_shipment(std::optional<ModuleId> source, ModuleId dest, Product product,
    Quantity quantity, Tick delay, bool market, Money total_cost, Quality quality)
{
    if (delay > std::numeric_limits<Tick>::max() - tick_) return false;
    const auto units = quantity * product_definition(product).handling_units;
    auto& destination = *modules_.at(dest).inventory;
    if (!destination.reserve_capacity(units)) return false;
    if (source && !modules_.at(*source).inventory->remove_stock(product, quantity)) {
        destination.release_capacity(units);
        return false;
    }
    const auto id = next_shipment_id_++;
    shipments_.emplace(id, Shipment{id, source, dest, product, quantity, total_cost, quality,
        tick_, tick_ + delay, market});
    return true;
}

void Simulation::process_arrivals()
{
    for (auto it = shipments_.begin(); it != shipments_.end();) {
        const auto& shipment = it->second;
        if (shipment.arrival_tick > tick_) {
            ++it;
            continue;
        }
        auto& received = shipment.market_purchase ? stats_.units_purchased : stats_.units_transferred;
        auto& destination = *modules_.at(shipment.destination_inventory).inventory;
        if (shipment.quantity > std::numeric_limits<Quantity>::max() - received ||
            !destination.receive_reserved_stock(shipment.product, shipment.quantity,
                shipment.total_cost, shipment.quality)) {
            // Keep the shipment and its reservation so later ticks can retry.
            ++it;
            continue;
        }
        received += shipment.quantity;
        it = shipments_.erase(it);
    }
}

Simulation Simulation::make_three_factory_scenario()
{
    Simulation s;
    s.profit_target_ = kFurnitureProfitTarget;
    const auto company = s.create_company("Player Company", kFurnitureStartingCash);
    auto beams=s.create_recipe("Saw beams",{{Product::Logs,2}},{{Product::Beams,1}},3,8);
    auto textiles=s.create_recipe("Weave textile",{{Product::Cotton,3}},{{Product::Textile,2}},4,10);
    auto chairs=s.create_recipe("Assemble chair",{{Product::Beams,1},{Product::Textile,2}},{{Product::Chairs,1}},5,15);
    // Recipe variants are intentionally mechanical prototypes: quality and
    // product differentiation are not modeled yet.
    s.create_recipe("Bulk-cut boards",{{Product::Logs,3}},{{Product::Boards,4}},6,20);
    s.create_recipe("Rapid-cut boards",{{Product::Logs,2}},{{Product::Boards,2}},2,14);
    s.create_recipe("Economy chair",{{Product::Beams,1},{Product::Textile,2}},{{Product::Chairs,1}},7,8);
    s.create_recipe("Express chair",{{Product::Beams,2},{Product::Textile,2}},{{Product::Chairs,1}},3,22);
    auto a=s.create_factory("Factory A - Timber Products",company,8),b=s.create_factory("Factory B - Textiles",company,8),c=s.create_factory("Factory C - Furniture",company,8);
    auto ai=s.add_inventory_cell(a,"Beam storage",StorageType::Generic,80);auto bi=s.add_inventory_cell(b,"Textile storage",StorageType::Generic,80);auto ci=s.add_inventory_cell(c,"Factory C inventory",StorageType::Generic,100);
    auto al=s.add_inventory_cell(a,"Log storage",StorageType::Generic,80);
    // Keep input/output routing explicit: the market feeds the log cell and the mill writes to beam storage.
    s.add_market_input_cell(a,"Buy logs",al,Product::Logs,30,4,12,1,0,90);
    s.add_manufacturing_cell(a,"Beam production",beams,{al},{ai});
    s.add_sales_cell(a,"Wholesale beams",SaleChannel::B2B,{ai},{{Product::Beams,{30}}},6);
    // Keep the two input buffers within Factory C's 100 handling-unit capacity
    // and leave room for chairs while the sales point waits for demand.
    s.add_internal_transfer_cell(a,"Send beams to Factory C",{{ai},ci,{{Product::Beams,10}},9,2});
    auto cotton=s.add_inventory_cell(b,"Cotton storage",StorageType::Generic,80);
    s.add_market_input_cell(b,"Buy cotton",cotton,Product::Cotton,40,6,7,1,0,85);
    s.add_manufacturing_cell(b,"Textile production",textiles,{cotton},{bi});
    s.add_internal_transfer_cell(b,"Send textile to Factory C",{{bi},ci,{{Product::Textile,15}},10,2});
    s.add_manufacturing_cell(c,"Chair production",chairs,{ci},{ci});
    const auto store=s.create_factory("Downtown Furniture Store",company,4);
    const auto store_inventory=s.add_inventory_cell(store,"Retail chair inventory",StorageType::Generic,50);
    s.add_internal_transfer_cell(c,"Supply Downtown Furniture Store",{{ci},store_inventory,{{Product::Chairs,10}},5,1,0});
    s.add_sales_cell(store,"Local chair sales",SaleChannel::B2C,{store_inventory},{{Product::Chairs,{120}}},5);
    s.set_market_demand({SaleChannel::B2B,Product::Beams,2,30});s.set_market_demand({SaleChannel::B2C,Product::Chairs,1,120});return s;
}

Simulation Simulation::make_recipe_competition_scenario()
{
    Simulation s;
    const auto economy=s.create_recipe("Economy chair",{{Product::Beams,1},{Product::Textile,2}},{{Product::Chairs,1}},7,8);
    const auto standard=s.create_recipe("Assemble chair",{{Product::Beams,1},{Product::Textile,2}},{{Product::Chairs,1}},5,15);
    const auto express=s.create_recipe("Express chair",{{Product::Beams,2},{Product::Textile,2}},{{Product::Chairs,1}},3,22);

    const auto add_firm=[&](std::string name,std::string factory_name,RecipeId recipe){
        const auto company=s.create_company(name,50000);
        const auto factory=s.create_factory(std::move(factory_name),company,6);
        const auto inventory=s.add_inventory_cell(factory,"Components and chair stock",StorageType::Generic,100);
        s.add_market_input_cell(factory,"Buy beams",inventory,Product::Beams,10,4,32,1);
        s.add_market_input_cell(factory,"Buy textiles",inventory,Product::Textile,20,6,16,1);
        // Two lines per firm make total production capacity exceed the shared
        // regional demand, so the firms genuinely compete for consumer sales.
        s.add_manufacturing_cell(factory,"Chair line 1",recipe,{inventory},{inventory});
        s.add_manufacturing_cell(factory,"Chair line 2",recipe,{inventory},{inventory});
        const auto store=s.create_factory(s.company(company).name+" Furniture Store",company,3);
        const auto store_inventory=s.add_inventory_cell(store,"Retail chair stock",StorageType::Generic,50);
        s.add_internal_transfer_cell(factory,"Supply furniture store",{{inventory},store_inventory,{{Product::Chairs,10}},5,1,0});
        s.add_sales_cell(store,"Chair retail sales",SaleChannel::B2C,{store_inventory},{{Product::Chairs,{120}}},5);
        return company;
    };

    add_firm("Economy Works","Economy Works Factory",economy);
    add_firm("Standard Furniture","Standard Furniture Factory",standard);
    add_firm("Express Furniture","Express Furniture Factory",express);
    // One regional chair market is shared by all three equal-price outlets.
    // Equal-price seller priority rotates every tick so company creation order
    // does not permanently decide who gets the sale.
    s.set_market_demand({SaleChannel::B2C,Product::Chairs,1,120});
    return s;
}

std::string Simulation::summary()const
{
    std::ostringstream o;o<<"Tick "<<tick_<<" | produced="<<stats_.units_produced<<" purchased="<<stats_.units_purchased<<" transferred="<<stats_.units_transferred<<" sold(B2B/B2C)="<<stats_.units_sold_b2b<<"/"<<stats_.units_sold_b2c<<" [rich/middle/poor="<<stats_.units_sold_rich<<"/"<<stats_.units_sold_middle_class<<"/"<<stats_.units_sold_poor<<"] unmet="<<stats_.unfilled_market_demand<<" transport(market/internal)="<<format_dollars(stats_.market_transport_costs)<<"/"<<format_dollars(stats_.internal_transport_costs)<<"\n";
    o << "Net profit target: " << format_dollars(profit_target_) << '\n';
    if(outcome_!=GameOutcome::InProgress)o<<"Outcome: "<<game_outcome_name(outcome_)<<" (Company "<<outcome_company_<<") — "<<outcome_message()<<"\n";
    for(const auto& f:factories_){o<<"Factory "<<f.first<<" ("<<f.second.name<<") cells="<<unsigned(f.second.used_cells)<<"/"<<unsigned(f.second.cell_capacity)<<"\n";
        for(auto mid:f.second.modules){const auto&m=modules_.at(mid);o<<"  "<<m.name<<" ["<<module_type_name(m.type)<<"]";
            if(m.inventory){for(const auto& stock:m.inventory->stock_by_product())o<<" "<<product_name(stock.first)<<"="<<stock.second<<" (quality "<<unsigned(m.inventory->quality(stock.first))<<", unit cost "<<format_dollars(m.inventory->unit_cost(stock.first))<<", value "<<format_dollars(m.inventory->stock_value(stock.first))<<")";}
            if(m.block_reason!=BlockReason::None) o<<" status="<<block_reason_name(m.block_reason)<<" ("<<m.block_detail<<")";
            o<<"\n";
        }
    }
    for(const auto& c:companies_)o<<"Company "<<c.second.name<<" cash="<<format_dollars(c.second.cash)<<" revenue="<<format_dollars(c.second.revenue)<<" expenses="<<format_dollars(c.second.operating_expenses)<<" COGS="<<format_dollars(c.second.cost_of_goods_sold)<<" labor_skill="<<c.second.labor_skill<<" labor_batches="<<c.second.labor_experience_batches<<"\n";
    return o.str();
}
std::string Simulation::state_hash()const
{
    std::ostringstream o;
    o<<tick_<<';'<<next_company_id_<<';'<<next_factory_id_<<';'<<next_module_id_<<';'<<next_recipe_id_<<';'<<next_shipment_id_<<';';
    for(const auto& entry:companies_){const auto& c=entry.second;o<<entry.first<<';';append_string(o,c.name);o<<c.cash<<';'<<c.starting_cash<<';'<<c.revenue<<';'<<c.operating_expenses<<';'<<c.cost_of_goods_sold<<';'<<c.units_sold<<';'<<c.labor_skill<<';'<<c.labor_experience_batches<<';';}
    for(const auto& entry:factories_){const auto& f=entry.second;o<<entry.first<<';'<<f.owner<<';';append_string(o,f.name);o<<static_cast<unsigned>(f.cell_capacity)<<';'<<static_cast<unsigned>(f.used_cells)<<';';for(auto id:f.modules)o<<id<<',';o<<';';}
    for(const auto& entry:recipes_){const auto& r=entry.second;o<<entry.first<<';';append_string(o,r.name);o<<r.duration_ticks<<';'<<r.processing_cost<<';';
        for(const auto& item:r.inputs)o<<static_cast<unsigned>(item.first)<<':'<<item.second<<',';
        o<<';';
        for(const auto& item:r.outputs)o<<static_cast<unsigned>(item.first)<<':'<<item.second<<',';
        o<<';';
    }
    for(const auto& entry:modules_){const auto& m=entry.second;o<<entry.first<<';'<<m.factory_id<<';';append_string(o,m.name);o<<static_cast<unsigned>(m.type)<<';'<<static_cast<unsigned>(m.footprint_cells)<<';'<<m.enabled<<';';
        o<<static_cast<bool>(m.inventory)<<';';if(m.inventory){o<<static_cast<unsigned>(m.inventory->storage_type())<<';'<<m.inventory->capacity()<<';'<<m.inventory->reserved_capacity()<<';';for(const auto& item:m.inventory->stock_by_product())o<<static_cast<unsigned>(item.first)<<':'<<item.second<<':'<<m.inventory->stock_value(item.first)<<':'<<unsigned(m.inventory->quality(item.first))<<',';o<<';';}
        o<<static_cast<bool>(m.recipe_id)<<';';if(m.recipe_id)o<<*m.recipe_id<<';';
        for(auto id:m.input_inventories)o<<id<<',';
        o<<';';
        for(auto id:m.output_inventories)o<<id<<',';
        o<<';';
        for(auto id:m.connected_inventories)o<<id<<',';
        o<<';';
        for(const auto& offer:m.sale_offers)o<<static_cast<unsigned>(offer.first)<<':'<<offer.second.unit_price<<',';
        o<<';'<<m.max_handling_units_per_tick<<';';
        o<<static_cast<bool>(m.market_input)<<';';if(m.market_input){const auto& r=*m.market_input;o<<r.destination_inventory<<';'<<static_cast<unsigned>(r.product)<<';'<<r.target_stock<<';'<<r.max_order_per_tick<<';'<<r.unit_price<<';'<<r.delivery_ticks<<';'<<r.delivery_cost_per_handling_unit<<';'<<unsigned(r.quality)<<';';}
        o<<static_cast<bool>(m.internal_transfer)<<';';if(m.internal_transfer){const auto& r=*m.internal_transfer;for(auto id:r.source_inventories)o<<id<<',';o<<';'<<r.destination_inventory<<';';for(const auto& target:r.target_stock)o<<static_cast<unsigned>(target.first)<<':'<<target.second<<',';o<<';'<<r.max_handling_units_per_tick<<';'<<r.delivery_ticks<<';'<<r.cost_per_handling_unit<<';';}
        o<<static_cast<bool>(m.active_batch)<<';';if(m.active_batch){const auto& b=*m.active_batch;o<<b.recipe_id<<';'<<b.start_tick<<';'<<b.finish_tick<<';';for(const auto& allocation:b.output_allocations){o<<allocation.first<<'{';for(const auto& output:allocation.second)o<<static_cast<unsigned>(output.first)<<':'<<output.second<<',';o<<'}';}o<<';';for(const auto& allocation:b.output_cost_allocations){o<<allocation.first<<'{';for(const auto& output:allocation.second)o<<static_cast<unsigned>(output.first)<<':'<<output.second<<',';o<<'}';}o<<';';for(const auto& allocation:b.output_quality_allocations){o<<allocation.first<<'{';for(const auto& output:allocation.second)o<<static_cast<unsigned>(output.first)<<':'<<unsigned(output.second)<<',';o<<'}';}o<<';';}
        o<<static_cast<unsigned>(m.block_reason)<<';';append_string(o,m.block_detail);
    }
    for(const auto& entry:shipments_){const auto& s=entry.second;o<<entry.first<<';'<<static_cast<bool>(s.source_inventory)<<';';if(s.source_inventory)o<<*s.source_inventory<<';';o<<s.destination_inventory<<';'<<static_cast<unsigned>(s.product)<<';'<<s.quantity<<';'<<s.total_cost<<';'<<unsigned(s.quality)<<';'<<s.dispatch_tick<<';'<<s.arrival_tick<<';'<<s.market_purchase<<';';}
    for(const auto& entry:market_demand_)o<<static_cast<unsigned>(entry.first.first)<<';'<<static_cast<unsigned>(entry.first.second)<<';'<<entry.second.units_per_tick<<';'<<entry.second.reference_price<<';'<<unsigned(entry.second.rich_share_percent)<<';'<<unsigned(entry.second.middle_class_share_percent)<<';'<<unsigned(entry.second.poor_share_percent)<<';';
    for(const auto& entry:demand_fraction_remainders_){o<<static_cast<unsigned>(entry.first.first)<<';'<<static_cast<unsigned>(entry.first.second)<<';';for(const auto remainder:entry.second)o<<remainder<<';';}
    o<<static_cast<unsigned>(outcome_)<<';'<<outcome_company_<<';';append_string(o,outcome_reason_);
    o<<stats_.units_produced<<';'<<stats_.units_purchased<<';'<<stats_.units_transferred<<';'<<stats_.units_sold_b2b<<';'<<stats_.units_sold_b2c<<';'<<stats_.unfilled_market_demand<<';'<<stats_.market_transport_costs<<';'<<stats_.internal_transport_costs<<';';
    o<<stats_.units_sold_rich<<';'<<stats_.units_sold_middle_class<<';'<<stats_.units_sold_poor<<';';
    // Omitting the original default preserves existing save and replay hashes.
    if (profit_target_ != kVictoryNetProfit) o << "profit_target=" << profit_target_ << ';';
    return hash_text(o.str());
}
} // namespace capitalism::sim
