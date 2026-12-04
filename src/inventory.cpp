// SPDX-License-Identifier: MPL-2.0

#include "capitalism/simulation.hpp"

#include <limits>
#include <stdexcept>

namespace capitalism::sim {

Inventory::Inventory(StorageType type, Quantity capacity_handling_units)
    : type_(type), capacity_handling_units_(capacity_handling_units)
{
    if (capacity_handling_units <= 0) throw std::invalid_argument("inventory capacity must be positive");
}

StorageType Inventory::storage_type() const { return type_; }
Quantity Inventory::capacity() const { return capacity_handling_units_; }
Quantity Inventory::reserved_capacity() const { return reserved_capacity_handling_units_; }
Quantity Inventory::used_capacity() const
{
    Quantity total = 0;
    for (const auto& item : stock_) total += item.second * product_definition(item.first).handling_units;
    return total;
}
Quantity Inventory::free_capacity() const { return capacity() - used_capacity() - reserved_capacity(); }
Quantity Inventory::stock(Product product) const
{
    const auto it = stock_.find(product);
    return it == stock_.end() ? 0 : it->second;
}
Quality Inventory::quality(Product product) const
{
    const auto it=quality_.find(product);
    return it==quality_.end()?kDefaultProductQuality:it->second;
}
Money Inventory::stock_value(Product product) const
{
    const auto it = stock_value_.find(product);
    return it == stock_value_.end() ? 0 : it->second;
}
Money Inventory::unit_cost(Product product) const
{
    const auto quantity = stock(product);
    return quantity == 0 ? 0 : stock_value(product) / quantity;
}
bool Inventory::cost_for_removal(Product product, Quantity amount, Money& value) const
{
    const auto quantity = stock(product);
    if (amount < 0 || quantity < amount) return false;
    if (amount == quantity) value = stock_value(product);
    else value = unit_cost(product) * amount;
    return true;
}
Quantity Inventory::free_stock(Product product) const { return stock(product); }
Quantity Inventory::physical_quantity() const
{
    Quantity total = 0;
    for (const auto& item : stock_) total += item.second;
    return total;
}
const std::map<Product, Quantity>& Inventory::stock_by_product() const { return stock_; }
bool Inventory::accepts(Product product) const { return product_definition(product).storage_type == type_; }
bool Inventory::can_add(Product product, Quantity amount) const
{
    return amount >= 0 && accepts(product) &&
        amount <= free_capacity() / product_definition(product).handling_units;
}
bool Inventory::add_stock(Product product, Quantity amount)
{
    return add_stock(product, amount, 0, kDefaultProductQuality);
}
bool Inventory::add_stock(Product product, Quantity amount, Money total_value)
{
    return add_stock(product,amount,total_value,kDefaultProductQuality);
}
bool Inventory::add_stock(Product product, Quantity amount, Money total_value, Quality incoming_quality)
{
    if (!can_add(product, amount) || total_value < 0 || incoming_quality>kMaxProductQuality ||
        (amount == 0 && total_value != 0) ||
        stock(product) > std::numeric_limits<Quantity>::max() - amount ||
        stock_value(product) > std::numeric_limits<Money>::max() - total_value) return false;
    if (amount == 0) return true;
    const auto old_quantity=stock(product);
    const auto total_quantity=old_quantity+amount;
    const auto old_quality=quality(product);
    if(old_quantity>std::numeric_limits<Quantity>::max()/std::max<Quality>(1,old_quality)||
       amount>std::numeric_limits<Quantity>::max()/std::max<Quality>(1,incoming_quality))return false;
    const auto old_weight=old_quantity*old_quality;
    const auto new_weight=amount*incoming_quality;
    if(old_weight>std::numeric_limits<Quantity>::max()-new_weight)return false;
    const auto quality_sum=old_weight+new_weight;
    auto blended_quality_value=quality_sum/total_quantity;
    if(quality_sum%total_quantity>=total_quantity/2+total_quantity%2)++blended_quality_value;
    const auto blended_quality=static_cast<Quality>(blended_quality_value);
    stock_[product] += amount;
    stock_value_[product] += total_value;
    quality_[product]=blended_quality;
    return true;
}
bool Inventory::receive_reserved_stock(Product product, Quantity quantity, Money total_value, Quality quality)
{
    const auto units = product_definition(product).handling_units;
    if (quantity <= 0 || quantity > reserved_capacity() / units) return false;
    const auto handling = quantity * units;
    reserved_capacity_handling_units_ -= handling;
    if (add_stock(product, quantity, total_value, quality)) return true;
    reserved_capacity_handling_units_ += handling;
    return false;
}
bool Inventory::remove_stock(Product product, Quantity amount)
{
    return remove_stock(product, amount, nullptr);
}
bool Inventory::remove_stock(Product product, Quantity amount, Money* removed_value)
{
    Money value = 0;
    if (!cost_for_removal(product, amount, value)) return false;
    stock_[product] -= amount;
    stock_value_[product] -= value;
    if (stock_[product] == 0) {
        stock_.erase(product);
        stock_value_.erase(product);
        quality_.erase(product);
    }
    if (removed_value) *removed_value = value;
    return true;
}
bool Inventory::reserve_capacity(Quantity handling_units)
{
    if (handling_units < 0 || free_capacity() < handling_units) return false;
    reserved_capacity_handling_units_ += handling_units;
    return true;
}
bool Inventory::release_capacity(Quantity handling_units)
{
    if (handling_units < 0 || reserved_capacity_handling_units_ < handling_units) return false;
    reserved_capacity_handling_units_ -= handling_units;
    return true;
}

} // namespace capitalism::sim
