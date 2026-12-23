#ifndef RAYTRACER_ACCEL_WIDEBVH_HPP
#define RAYTRACER_ACCEL_WIDEBVH_HPP

#include "raytracer/Accel/BinaryBvh.hpp"
#include "raytracer/Math/Bounds.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace raytracer
{

// ! read by src/Gpu/Kernel/Traversal.cl, which decodes the same bits.
struct ChildReference
{
    static constexpr auto leafBit = 1U << 31U;
    static constexpr auto shapeBit = 1U << 30U;
    static constexpr auto countShift = 27U;
    static constexpr auto countMask = 7U;
    static constexpr auto indexMask = (1U << countShift) - 1;

    [[nodiscard]] static constexpr auto leaf(
        std::uint32_t first, std::uint32_t count, bool isShape
    ) -> std::uint32_t
    {
        return leafBit | (isShape ? shapeBit : 0) | ((count - 1) << countShift) | first;
    }

    [[nodiscard]] static constexpr auto isLeaf(
        std::uint32_t reference
    ) -> bool
    {
        return (reference & leafBit) != 0;
    }

    [[nodiscard]] static constexpr auto isShape(
        std::uint32_t reference
    ) -> bool
    {
        return (reference & shapeBit) != 0;
    }

    [[nodiscard]] static constexpr auto count(
        std::uint32_t reference
    ) -> std::uint32_t
    {
        return ((reference >> countShift) & countMask) + 1;
    }

    [[nodiscard]] static constexpr auto index(
        std::uint32_t reference
    ) -> std::uint32_t
    {
        return reference & indexMask;
    }
};

// ! bounds are ordered lower x, upper x, lower y, upper y, lower z, upper z.
template <std::size_t Width>
struct alignas(
    Width * sizeof(float)
) WideNode
{
    std::array<std::array<float, Width>, 6> bounds{};
    std::array<std::uint32_t, Width> children{};
};

template <std::size_t Width> struct WideBvh
{
    using Node = WideNode<Width>;

    std::vector<Node> nodes;
    std::vector<std::uint32_t> primitives;

    [[nodiscard]] static auto from(
        BinaryBvh binary
    ) -> WideBvh
    {
        WideBvh result{.nodes = {}, .primitives = std::move(binary.primitives)};
        result.nodes.reserve((binary.nodes.size() / 2) + 1);

        if (!binary.nodes.empty())
        {
            result.append(binary.nodes, 0);
        }

        return result;
    }

private:

    auto append(
        const std::vector<BinaryNode>& binary, std::uint32_t root
    ) -> std::uint32_t
    {
        std::array<std::uint32_t, Width> children{};
        auto count = std::size_t{0};

        if (binary[root].isLeaf())
        {
            children[count++] = root;
        }
        else
        {
            children[count++] = binary[root].left;
            children[count++] = binary[root].left + 1;
        }

        while (count < Width)
        {
            const auto end = children.begin() + static_cast<std::ptrdiff_t>(count);
            const auto widest = std::ranges::max_element(
                children.begin(), end, {}, [&](std::uint32_t child) -> float {
                    const auto& node = binary[child];
                    return node.isLeaf() ? -1 : node.bounds.halfArea();
                }
            );

            if (binary[*widest].isLeaf())
            {
                break;
            }

            const auto left = binary[*widest].left;
            *widest = left;
            children[count++] = left + 1;
        }

        const auto index = static_cast<std::uint32_t>(nodes.size());
        nodes.emplace_back();

        for (auto slot = std::size_t{0}; slot < Width; ++slot)
        {
            const auto isUsed = slot < count;
            const auto bounds = isUsed ? binary[children[slot]].bounds : Bounds{};
            const auto reference = isUsed ? referenceTo(binary, children[slot]) : 0;
            auto& node = nodes[index];

            for (auto axis = std::size_t{0}; axis < 3; ++axis)
            {
                node.bounds[axis * 2][slot] = bounds.lower[axis];
                node.bounds[(axis * 2) + 1][slot] = bounds.upper[axis];
            }

            node.children[slot] = reference;
        }

        return index;
    }

    auto referenceTo(
        const std::vector<BinaryNode>& binary, std::uint32_t child
    ) -> std::uint32_t
    {
        const auto& node = binary[child];

        return node.isLeaf() ? ChildReference::leaf(node.first, node.count, node.isShapeLeaf)
                             : append(binary, child);
    }
};

} // namespace raytracer

#endif // RAYTRACER_ACCEL_WIDEBVH_HPP
