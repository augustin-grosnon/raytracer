#include "raytracer/Viewer/KeyMap.hpp"

#include <cstddef>
#include <gtest/gtest.h>

using raytracer::Action;
using raytracer::KeyMap;

namespace
{

auto numbered() -> KeyMap
{
    KeyMap::Keys keys{};

    for (auto index = std::size_t{0}; index < keys.size(); ++index)
    {
        keys[index] = static_cast<int>(index) + 10;
    }

    return KeyMap(keys);
}

} // namespace

TEST(
    KeyMapTest, SwapsKeysThatWouldCollide
)
{
    auto keys = numbered();
    const auto forward = keys.keyOf(Action::Forward);
    const auto left = keys.keyOf(Action::Left);
    keys.bind(Action::Forward, left);

    EXPECT_EQ(keys.keyOf(Action::Forward), left);
    EXPECT_EQ(keys.keyOf(Action::Left), forward);
}

TEST(
    KeyMapTest, SharesAKeyBetweenAPlainAndACtrlAction
)
{
    auto keys = numbered();
    const auto right = keys.keyOf(Action::Right);
    keys.bind(Action::Duplicate, right);

    EXPECT_EQ(keys.keyOf(Action::Duplicate), right);
    EXPECT_EQ(keys.keyOf(Action::Right), right);
}

TEST(
    KeyMapTest, ReadsWhatItWrites
)
{
    auto keys = numbered();
    keys.bind(Action::Up, 77);
    keys.bind(Action::Forward, keys.keyOf(Action::Left));
    keys.bind(Action::Left, keys.keyOf(Action::Next));
    auto read = numbered();
    read.read(keys.changesFrom(numbered()));

    EXPECT_EQ(read, keys);
}

TEST(
    KeyMapTest, WritesOnlyTheChanges
)
{
    auto keys = numbered();
    keys.bind(Action::Up, 77);

    EXPECT_EQ(keys.changesFrom(numbered()), "up 77\n");
}

TEST(
    KeyMapTest, IgnoresLinesItDoesNotKnow
)
{
    auto keys = numbered();
    keys.read("forward\nfly 12\nup zero\nleft -3\n\n");

    EXPECT_EQ(keys, numbered());
}
