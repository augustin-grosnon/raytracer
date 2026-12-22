#ifndef RAYTRACER_MATH_ALIASTABLE_HPP
#define RAYTRACER_MATH_ALIASTABLE_HPP

#include <cstdint>
#include <span>
#include <vector>

namespace raytracer
{

class AliasTable
{
public:

    // ! read by src/Gpu/Kernel/Types.cl, which declares the same layout.
    struct Entry
    {
        float threshold = 1;
        std::uint32_t alias = 0;
        float probability = 0;
    };

    AliasTable() = default;

    explicit AliasTable(std::span<const float> weights);

    [[nodiscard]] auto pick(float random) const -> std::uint32_t;

    [[nodiscard]] auto probability(
        std::uint32_t index
    ) const -> float
    {
        return entries_[index].probability;
    }

    [[nodiscard]] auto entries() const -> std::span<const Entry>
    {
        return entries_;
    }

private:

    std::vector<Entry> entries_;
};

} // namespace raytracer

#endif // RAYTRACER_MATH_ALIASTABLE_HPP
