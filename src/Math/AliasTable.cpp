#include "raytracer/Math/AliasTable.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <vector>

namespace raytracer
{

AliasTable::AliasTable(
    std::span<const float> weights
)
    : entries_(weights.size())
{
    const auto total = std::reduce(weights.begin(), weights.end(), 0.0);
    const auto count = static_cast<double>(weights.size());

    std::vector<double> scaled(weights.size());
    std::vector<std::uint32_t> small;
    std::vector<std::uint32_t> large;

    for (auto index = std::size_t{0}; index < weights.size(); ++index)
    {
        const auto probability = total > 0 ? weights[index] / total : 1 / count;
        const auto entry = static_cast<std::uint32_t>(index);

        scaled[index] = probability * count;
        entries_[index] = {
            .threshold = 1, .alias = entry, .probability = static_cast<float>(probability)};
        (scaled[index] < 1 ? small : large).push_back(entry);
    }

    while (!small.empty() && !large.empty())
    {
        const auto below = small.back();
        const auto above = large.back();
        small.pop_back();

        entries_[below].threshold = static_cast<float>(scaled[below]);
        entries_[below].alias = above;
        scaled[above] -= 1 - scaled[below];

        if (scaled[above] < 1)
        {
            large.pop_back();
            small.push_back(above);
        }
    }
}

auto AliasTable::pick(
    float random
) const -> std::uint32_t
{
    const auto count = static_cast<std::uint32_t>(entries_.size());
    const auto position = random * static_cast<float>(count);
    const auto index = std::min(static_cast<std::uint32_t>(position), count - 1);
    const auto& entry = entries_[index];

    return position - static_cast<float>(index) < entry.threshold ? index : entry.alias;
}

} // namespace raytracer
