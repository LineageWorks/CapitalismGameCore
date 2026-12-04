// SPDX-License-Identifier: MPL-2.0

#include "capitalism/simulation.hpp"

#include <algorithm>
#include <limits>
#include <sstream>

namespace capitalism::sim {
namespace {

bool multiply_cost(Quantity units, Money rate, Money& result)
{
    if (units < 0 || rate < 0 || (rate != 0 && units > std::numeric_limits<Money>::max() / rate)) return false;
    result = units * rate;
    return true;
}

bool add_cost(Money left, Money right, Money& result)
{
    if (left < 0 || right < 0 || left > std::numeric_limits<Money>::max() - right) return false;
    result = left + right;
    return true;
}

} // namespace

bool Simulation::plan_input_consumption(const FactoryModule& m,const Recipe& r,
    std::map<ModuleId,std::map<Product,Quantity>>& plan,std::string& detail)const
{
    for(const auto& input:r.inputs){Quantity needed=input.second;
        for(auto id:m.input_inventories){auto available=modules_.at(id).inventory->stock(input.first)-plan[id][input.first];auto take=std::min(needed,available);plan[id][input.first]+=take;needed-=take;if(!needed)break;}
        if(needed){std::ostringstream d;d<<product_name(input.first)<<" needs "<<input.second<<", available "<<(input.second-needed);detail=d.str();return false;}}
    return true;
}
bool Simulation::plan_output_storage(const FactoryModule& m,const Recipe& r,
    std::map<ModuleId,std::map<Product,Quantity>>& plan)const
{
    auto free_by_inventory=std::map<ModuleId,Quantity>();for(auto id:m.output_inventories)free_by_inventory[id]=modules_.at(id).inventory->free_capacity();
    for(const auto& output:r.outputs){Quantity left=output.second;for(auto id:m.output_inventories){auto& inv=*modules_.at(id).inventory;if(!inv.accepts(output.first))continue;
        auto unit=product_definition(output.first).handling_units;auto amount=std::min(left,free_by_inventory[id]/unit);if(amount>0){plan[id][output.first]+=amount;free_by_inventory[id]-=amount*unit;left-=amount;}if(!left)break;}
        if(left)return false;}return true;
}

void Simulation::complete_production()
{
    for (auto& [id, module] : modules_) {
        if (!module.active_batch || module.active_batch->finish_tick > tick_) continue;
        const auto& batch = *module.active_batch;
        std::map<ModuleId, Inventory> staged;
        Quantity produced = stats_.units_produced;
        bool complete = true;
        for (const auto& [destination, outputs] : batch.output_allocations) {
            auto& inventory = staged.emplace(destination, *modules_.at(destination).inventory).first->second;
            for (const auto& [product, quantity] : outputs) {
                if (quantity > std::numeric_limits<Quantity>::max() - produced ||
                    !inventory.receive_reserved_stock(product, quantity,
                        batch.output_cost_allocations.at(destination).at(product),
                        batch.output_quality_allocations.at(destination).at(product))) {
                    complete = false;
                    break;
                }
                produced += quantity;
            }
            if (!complete) break;
        }
        if (!complete) {
            set_blocked(module, BlockReason::CostOverflow, "cannot record finished stock or production totals");
            continue;
        }

        for (auto& [destination, inventory] : staged)
            modules_.at(destination).inventory = std::move(inventory);
        stats_.units_produced = produced;
        auto& company = companies_.at(factories_.at(module.factory_id).owner);
        if (company.labor_experience_batches < std::numeric_limits<std::uint64_t>::max()) {
            ++company.labor_experience_batches;
            if (company.labor_experience_batches % kLaborBatchesPerSkillPoint == 0 &&
                company.labor_skill < std::numeric_limits<std::uint64_t>::max())
                ++company.labor_skill;
        }
        module.active_batch.reset();
        set_blocked(module, BlockReason::None, {});
    }
}
void Simulation::process_market_inputs()
{
    for(auto& item:modules_){auto&m=item.second;if(m.type!=ModuleType::MarketInput||!m.market_input)continue;if(!m.enabled){set_blocked(m,BlockReason::Disabled,{});continue;}
        const auto rule=*m.market_input;auto& inv=*modules_.at(rule.destination_inventory).inventory;
        // Count orders already in transit toward the target to avoid repeatedly
        // buying the same stock during a multi-tick delivery lead time.
        Quantity pending=inbound_quantity(rule.destination_inventory,rule.product);Quantity gap=std::max<Quantity>(0,rule.target_stock-inv.stock(rule.product)-pending);
        if(gap==0){
            if(inv.stock(rule.product)>=rule.target_stock)set_blocked(m,BlockReason::TargetStockReached,"on-hand stock satisfies the target");
            else set_blocked(m,BlockReason::WaitingForDelivery,"incoming shipments cover the remaining target");
            continue;
        }
        const Quantity handling_per_unit=product_definition(rule.product).handling_units;
        Quantity qty=std::min({gap,rule.max_order_per_tick,inv.free_capacity()/handling_per_unit});
        if(qty<=0){set_blocked(m,BlockReason::DestinationStorageFull,"no compatible free capacity for this purchase");continue;}
        Money goods_cost=0,transport_cost=0,total_cost=0;
        auto& company=companies_.at(factories_.at(m.factory_id).owner);
        if(!multiply_cost(qty,rule.unit_price,goods_cost)||
           !multiply_cost(qty*handling_per_unit,rule.delivery_cost_per_handling_unit,transport_cost)||
           !add_cost(goods_cost,transport_cost,total_cost)){
            set_blocked(m,BlockReason::CostOverflow,"cannot represent purchase and delivery cost");continue;
        }
        if(company.cash<total_cost){
            set_blocked(m,BlockReason::InsufficientCash,"purchase needs "+std::to_string(total_cost)+
                " cash; company has "+std::to_string(company.cash));
            lose(company.id,"could not afford market purchase and delivery (needed "+
                std::to_string(total_cost)+", had "+std::to_string(company.cash)+")");
            return;
        }
        if (company.operating_expenses > std::numeric_limits<Money>::max() - total_cost ||
            stats_.market_transport_costs > std::numeric_limits<Money>::max() - transport_cost ||
            !create_shipment({}, rule.destination_inventory, rule.product, qty,
                rule.delivery_ticks, true, total_cost, rule.quality)) {
            set_blocked(m, BlockReason::CostOverflow, "cannot record purchase dispatch");
            continue;
        }
        // Charge purchases and freight once the shipment is dispatched.
        company.cash-=total_cost;company.operating_expenses+=total_cost;stats_.market_transport_costs+=transport_cost;
        set_blocked(m,BlockReason::WaitingForDelivery,"purchase and delivery dispatched");
    }
}
void Simulation::process_internal_transfers()
{
    for(auto& item:modules_){auto&m=item.second;if(m.type!=ModuleType::InternalSale||!m.internal_transfer)continue;if(!m.enabled){set_blocked(m,BlockReason::Disabled,{});continue;}
        const auto rule=*m.internal_transfer;auto& dest=*modules_.at(rule.destination_inventory).inventory;Quantity throughput=rule.max_handling_units_per_tick;
        bool target_gap=false,source_stock=false,destination_space=false,dispatched=false,insufficient_cash=false,cost_overflow=false;
        Money unaffordable_cost=0;
        auto& company=companies_.at(factories_.at(m.factory_id).owner);
        std::vector<std::pair<Product,Quantity>> targets(rule.target_stock.begin(),rule.target_stock.end());
        // Rotate shared-throughput priorities over time so product ordering
        // cannot permanently starve later targets.
        if(targets.size()>1)std::rotate(targets.begin(),targets.begin()+(tick_%targets.size()),targets.end());
        for(const auto& target:targets){
            Quantity pending=inbound_quantity(rule.destination_inventory,target.first);
            Quantity gap=std::max<Quantity>(0,target.second-dest.stock(target.first)-pending);
            if(gap==0)continue;
            target_gap=true;
            const auto handling_per_unit=product_definition(target.first).handling_units;
            for(auto source:rule.source_inventories){
                auto& inv=*modules_.at(source).inventory;
                if(inv.stock(target.first)>0)source_stock=true;
                if(dest.free_capacity()>=handling_per_unit)destination_space=true;
                Quantity qty=std::min({gap,inv.stock(target.first),throughput/handling_per_unit,dest.free_capacity()/handling_per_unit});
                if(qty<=0)continue;
                const Quantity handling=qty*handling_per_unit;
                Money cost=0,carried_value=0,shipment_value=0;
                if(!multiply_cost(handling,rule.cost_per_handling_unit,cost)){cost_overflow=true;break;}
                if(company.cash<cost){insufficient_cash=true;unaffordable_cost=cost;break;}
                if(!inv.cost_for_removal(target.first,qty,carried_value)||!add_cost(carried_value,cost,shipment_value)){
                    cost_overflow=true;
                    break;
                }
                if (company.operating_expenses > std::numeric_limits<Money>::max() - cost ||
                    stats_.internal_transport_costs > std::numeric_limits<Money>::max() - cost ||
                    !create_shipment(source, rule.destination_inventory, target.first, qty,
                        rule.delivery_ticks, false, shipment_value, inv.quality(target.first))) {
                    cost_overflow = true;
                    break;
                }
                company.cash-=cost;company.operating_expenses+=cost;stats_.internal_transport_costs+=cost;
                throughput-=handling;gap-=qty;dispatched=true;
                if(throughput<=0)break;
            }
            if(insufficient_cash||throughput<=0)break;
        }
        if(cost_overflow)set_blocked(m,BlockReason::CostOverflow,"cannot represent transferred product cost");
        else if(insufficient_cash){
            set_blocked(m,BlockReason::InsufficientCash,"delivery needs "+std::to_string(unaffordable_cost)+
                " cash; company has "+std::to_string(company.cash));
            lose(company.id,"could not afford internal delivery (needed "+
                std::to_string(unaffordable_cost)+", had "+std::to_string(company.cash)+")");
            return;
        }
        else if(dispatched)set_blocked(m,BlockReason::WaitingForDelivery,"internal shipment dispatched");
        else if(!target_gap)set_blocked(m,BlockReason::TargetStockReached,"destination has reached target stock");
        else if(!source_stock)set_blocked(m,BlockReason::MissingStock,"no source inventory has the requested product");
        else if(!destination_space)set_blocked(m,BlockReason::DestinationStorageFull,"destination has no compatible free capacity");
        else set_blocked(m,BlockReason::WaitingForDelivery,"transfer is waiting for throughput or an incoming shipment");
    }
}
void Simulation::process_sales(SaleChannel channel)
{
    std::map<ModuleId,Quantity> remaining_handling;
    const auto expected_type=channel==SaleChannel::B2B?ModuleType::B2BSale:ModuleType::B2CSale;
    for (auto& [id, module] : modules_) {
        if (module.type != expected_type) continue;
        if (!module.enabled) {
            set_blocked(module, BlockReason::Disabled, {});
            continue;
        }
        remaining_handling.emplace(id, module.max_handling_units_per_tick);
        set_blocked(module, BlockReason::NoDemand, "no order reached this outlet this tick");
    }
    std::vector<MarketDemandRule> demands;
    for(const auto& entry:market_demand_)if(entry.first.first==channel)demands.push_back(entry.second);
    // Sales handling is shared across products. Rotate demand priority by tick
    // to prevent deterministic ordering from permanently starving products.
    if(demands.size()>1)std::rotate(demands.begin(),demands.begin()+(tick_%demands.size()),demands.end());
    for(const auto& demand:demands){
        std::vector<FactoryModule*> eligible_outlets;
        for(auto& item:modules_){auto& m=item.second;
            if(m.type==expected_type&&m.enabled&&m.sale_offers.count(demand.product))eligible_outlets.push_back(&m);

        }

        // Rotate class order as well as tied sellers so neither demographics
        // nor company IDs get a permanent first claim on scarce stock.
        const std::array<unsigned,3> shares={demand.rich_share_percent,demand.middle_class_share_percent,demand.poor_share_percent};
        const std::array<unsigned,3> quality_premiums={kRichQualityPricePremiumPercent,kMiddleClassQualityPricePremiumPercent,kPoorQualityPricePremiumPercent};
        std::array<unsigned,3> class_order={0,1,2};
        if(channel==SaleChannel::B2C)std::rotate(class_order.begin(),class_order.begin()+(tick_%class_order.size()),class_order.end());
        else {class_order={0,0,0};}
        auto effective_price=[&](const FactoryModule* outlet,unsigned class_index){
            const Money price=outlet->sale_offers.at(demand.product).unit_price;
            if(channel==SaleChannel::B2B)return price;
            Quantity quantity=0,quality_mass=0;
            for(const auto inventory_id:outlet->connected_inventories){
                const auto& inventory=*modules_.at(inventory_id).inventory;
                const Quantity amount=inventory.stock(demand.product);
                if(amount>0){quantity+=amount;quality_mass+=amount*inventory.quality(demand.product);}
            }
            const auto quality=quantity>0?static_cast<Quality>(quality_mass/quantity):kDefaultProductQuality;
            const Money premium=static_cast<Money>(demand.reference_price)*quality_premiums[class_index]*(kMaxProductQuality-quality)/10000;
            return price+premium;
        };
        const unsigned class_count=channel==SaleChannel::B2B?1:3;
        auto& credits=demand_fraction_remainders_[{channel,demand.product}];
        std::array<Quantity,3> class_remaining{};
        std::array<Quantity,3> class_credit{};
        Quantity total_credit=0;
        for(unsigned class_index=0;class_index<class_count;++class_index){
            const unsigned share=channel==SaleChannel::B2B?100:shares[class_index];
            if(share==0){credits[class_index]=0;continue;}
            const auto best_outlet=eligible_outlets.empty()?static_cast<FactoryModule*>(nullptr):
                *std::min_element(eligible_outlets.begin(),eligible_outlets.end(),
                    [&](const auto* left,const auto* right){return effective_price(left,class_index)<effective_price(right,class_index);});
            const Money best_price=best_outlet?effective_price(best_outlet,class_index):0;
            const Money denominator=demand.reference_price+best_price;
            const Quantity base_scaled=demand.units_per_tick*share*kDemandFractionScale/100;
            Quantity predicted_scaled=base_scaled;
            if(!eligible_outlets.empty()&&denominator>0){
                const Money factor_scaled=(2*demand.reference_price)*kDemandFractionScale/denominator;
                predicted_scaled=(base_scaled/kDemandFractionScale)*factor_scaled+
                    (base_scaled%kDemandFractionScale)*factor_scaled/kDemandFractionScale;
            }
            class_credit[class_index]=predicted_scaled+credits[class_index];
            total_credit+=class_credit[class_index];
        }
        const Quantity total_demand=total_credit/kDemandFractionScale;
        Quantity rounded_demand=0;
        for(unsigned class_index=0;class_index<class_count;++class_index){
            const auto credit=class_credit[class_index];
            if(credit>0){
                class_remaining[class_index]=credit/kDemandFractionScale;
                credits[class_index]=credit%kDemandFractionScale;
            }else credits[class_index]=credit;
            rounded_demand+=class_remaining[class_index];
        }
        while(rounded_demand<total_demand){
            unsigned selected=class_count;
            for(unsigned offset=0;offset<class_count;++offset){
                const unsigned candidate=(tick_+offset)%class_count;
                if(shares[candidate]==0&&channel==SaleChannel::B2C)continue;
                if(selected==class_count||credits[candidate]>credits[selected])selected=candidate;
            }
            if(selected==class_count)break;
            ++class_remaining[selected];credits[selected]-=kDemandFractionScale;++rounded_demand;
        }
        while(rounded_demand>total_demand){
            unsigned selected=class_count;
            for(unsigned offset=0;offset<class_count;++offset){
                const unsigned candidate=(tick_+offset)%class_count;
                if(class_remaining[candidate]<=0)continue;
                if(selected==class_count||credits[candidate]<credits[selected])selected=candidate;
            }
            if(selected==class_count)break;
            --class_remaining[selected];credits[selected]+=kDemandFractionScale;--rounded_demand;
        }
        for(unsigned class_position=0;class_position<class_count;++class_position){
            const auto class_index=class_order[class_position];
            if(channel==SaleChannel::B2C&&shares[class_index]==0)continue;
            std::vector<FactoryModule*> outlets=eligible_outlets;
            std::sort(outlets.begin(),outlets.end(),[&](const auto* left,const auto* right){
                const auto lp=effective_price(left,class_index),rp=effective_price(right,class_index);
                return lp==rp?left->id<right->id:lp<rp;
            });
            for(std::size_t begin=0;begin<outlets.size();){
                std::size_t end=begin+1;
                const auto price=effective_price(outlets[begin],class_index);
                while(end<outlets.size()&&effective_price(outlets[end],class_index)==price)++end;
                const auto group_size=end-begin;
                if(group_size>1){
                    const auto offset=static_cast<std::size_t>(tick_%group_size);
                    std::rotate(outlets.begin()+static_cast<std::ptrdiff_t>(begin),
                        outlets.begin()+static_cast<std::ptrdiff_t>(begin+offset),
                        outlets.begin()+static_cast<std::ptrdiff_t>(end));
                }
                begin=end;
            }

            Quantity remaining=class_remaining[class_index];
            if (remaining == 0) continue;
            for(auto* outlet:outlets){auto&m=*outlet;
                auto offer=m.sale_offers.find(demand.product);
                Quantity& handling=remaining_handling.at(m.id);
                const Quantity handling_per_unit=product_definition(demand.product).handling_units;
                bool cost_overflow=false;
                for(auto inv_id:m.connected_inventories){auto& inv=*modules_.at(inv_id).inventory;Quantity q=std::min({remaining,inv.stock(demand.product),handling/handling_per_unit});if(!q)continue;
                    auto& company=companies_.at(factories_.at(m.factory_id).owner);
                    Money sold_cost = 0;
                    Money revenue = 0;
                    auto& units_sold = channel == SaleChannel::B2B ? stats_.units_sold_b2b : stats_.units_sold_b2c;
                    if (!inv.cost_for_removal(demand.product, q, sold_cost) ||
                        company.cost_of_goods_sold > std::numeric_limits<Money>::max() - sold_cost ||
                        !multiply_cost(q, offer->second.unit_price, revenue) ||
                        company.cash > std::numeric_limits<Money>::max() - revenue ||
                        company.revenue > std::numeric_limits<Money>::max() - revenue ||
                        company.units_sold > std::numeric_limits<Quantity>::max() - q ||
                        units_sold > std::numeric_limits<Quantity>::max() - q) {
                        set_blocked(m, BlockReason::CostOverflow, "cannot record sale income or cost");
                        cost_overflow=true;
                        break;
                    }
                    inv.remove_stock(demand.product,q);company.cost_of_goods_sold+=sold_cost;remaining-=q;handling-=q*handling_per_unit;
                    company.cash+=revenue;company.revenue+=revenue;company.units_sold+=q;
                    units_sold += q;
                    if(channel==SaleChannel::B2C) {
                        if(class_index==0)stats_.units_sold_rich+=q;
                        else if(class_index==1)stats_.units_sold_middle_class+=q;
                        else stats_.units_sold_poor+=q;
                    }
                    check_victory(company);
                    if(outcome_!=GameOutcome::InProgress)return;
                    if(!remaining||!handling)break;}
                if(cost_overflow) continue;
                if(remaining==0)set_blocked(m,BlockReason::None,{});
                else {
                    bool stock_remains=false;
                    for(auto inv_id:m.connected_inventories)if(modules_.at(inv_id).inventory->stock(demand.product)>0){stock_remains=true;break;}
                    if(stock_remains&&handling<handling_per_unit)set_blocked(m,BlockReason::ThroughputLimit,"remaining throughput cannot handle another unit");
                    else set_blocked(m,BlockReason::MissingStock,"no available stock for current demand");
                }
                if(!remaining)break;
            }
            stats_.unfilled_market_demand+=remaining;
        }
    }
}
void Simulation::start_production()
{
    for(auto& item:modules_){auto&m=item.second;if(m.type!=ModuleType::Manufacturing||!m.recipe_id)continue;
        if (m.active_batch && m.active_batch->finish_tick <= tick_) continue;
        if(!m.enabled){set_blocked(m,BlockReason::Disabled,{});continue;}if(m.active_batch){set_blocked(m,BlockReason::ActiveBatch,"recipe is running");continue;}
        const auto& recipe=recipes_.at(*m.recipe_id);auto& company=companies_.at(factories_.at(m.factory_id).owner);
        std::map<ModuleId,std::map<Product,Quantity>> consumption,allocation;std::string detail;
        if(!plan_input_consumption(m,recipe,consumption,detail)){set_blocked(m,BlockReason::MissingInput,detail);continue;}
        if(!plan_output_storage(m,recipe,allocation)){set_blocked(m,BlockReason::OutputStorageFull,"no compatible output capacity");continue;}
        Money batch_cost=recipe.processing_cost;
        bool cost_valid=true;
        Quantity material_quantity=0,weighted_quality=0;
        for(const auto& consumed:consumption)for(const auto& product:consumed.second){Money input_cost=0;const auto quantity=product.second;const auto quality=modules_.at(consumed.first).inventory->quality(product.first);if(!modules_.at(consumed.first).inventory->cost_for_removal(product.first,quantity,input_cost)||!add_cost(batch_cost,input_cost,batch_cost))cost_valid=false;if(quantity>std::numeric_limits<Quantity>::max()-material_quantity||quantity>std::numeric_limits<Quantity>::max()/std::max<Quality>(1,quality)||quantity*quality>std::numeric_limits<Quantity>::max()-weighted_quality)cost_valid=false;else{material_quantity+=quantity;weighted_quality+=quantity*quality;}}
        Quantity output_units=0;
        for(const auto& assigned:allocation)for(const auto& product:assigned.second){if(output_units>std::numeric_limits<Quantity>::max()-product.second)cost_valid=false;else output_units+=product.second;}
        if(!cost_valid||output_units<=0||material_quantity<=0||
            recipe.duration_ticks>std::numeric_limits<Tick>::max()-tick_||
            company.operating_expenses>std::numeric_limits<Money>::max()-recipe.processing_cost){set_blocked(m,BlockReason::CostOverflow,"cannot calculate batch product costs or quality");continue;}
        if(company.cash<recipe.processing_cost){
            set_blocked(m,BlockReason::InsufficientCash,"production needs "+std::to_string(recipe.processing_cost)+
                " cash; company has "+std::to_string(company.cash));
            lose(company.id,"could not afford production batch (needed "+
                std::to_string(recipe.processing_cost)+", had "+std::to_string(company.cash)+")");
            return;
        }
        std::map<ModuleId,std::map<Product,Money>> output_costs;
        const auto material_quality=static_cast<Quality>(weighted_quality/material_quantity +
            (weighted_quality%material_quantity >= material_quantity/2 + material_quantity%2 ? 1 : 0));
        const auto effective_labor_skill=std::min<std::uint64_t>(company.labor_skill,kMaxProductQuality);
        const auto output_quality=static_cast<Quality>((material_quality*kMaterialQualityWeightPercent+effective_labor_skill*kLaborQualityWeightPercent+50)/100);
        std::map<ModuleId,std::map<Product,Quality>> output_qualities;
        Money cost_per_unit=batch_cost/output_units;
        Money undistributed=batch_cost%output_units;
        std::pair<ModuleId,Product> last_output{};
        for(const auto& assigned:allocation)for(const auto& product:assigned.second){
            output_costs[assigned.first][product.first]=cost_per_unit*product.second;
            output_qualities[assigned.first][product.first]=output_quality;
            last_output={assigned.first,product.first};
        }
        output_costs[last_output.first][last_output.second]+=undistributed;
        // Reserve all output space before consuming inputs, making batch start
        // atomic if a destination cannot hold the planned production.
        bool reserved=true;for(const auto& a:allocation)for(const auto& out:a.second)if(!modules_.at(a.first).inventory->reserve_capacity(out.second*product_definition(out.first).handling_units)){reserved=false;break;}
        if(!reserved){for(const auto&a:allocation)for(const auto&out:a.second)modules_.at(a.first).inventory->release_capacity(out.second*product_definition(out.first).handling_units);set_blocked(m,BlockReason::OutputStorageFull,"output capacity reservation failed");continue;}
        for(const auto& c:consumption)for(const auto& p:c.second)modules_.at(c.first).inventory->remove_stock(p.first,p.second);
        company.cash-=recipe.processing_cost;
        company.operating_expenses+=recipe.processing_cost;
        m.active_batch=ProductionBatch{recipe.id,tick_,tick_+recipe.duration_ticks,std::move(allocation),std::move(output_costs),std::move(output_qualities)};set_blocked(m,BlockReason::ActiveBatch,"recipe is running");
    }
}
} // namespace capitalism::sim
