#include "raytracer/Viewer/EditHistory.hpp"

#include <gtest/gtest.h>

namespace
{

using History = raytracer::EditHistory<int>;

auto historyOf(
    int count
) -> History
{
    History history;
    history.restart(0);

    for (auto state = 1; state < count; ++state)
    {
        history.record(state);
    }

    return history;
}

} // namespace

TEST(
    EditHistoryTest, GoesBackAndForward
)
{
    auto history = historyOf(3);
    EXPECT_FALSE(history.canRedo());
    EXPECT_EQ(history.undo(), 1);
    EXPECT_EQ(history.undo(), 0);
    EXPECT_FALSE(history.canUndo());
    EXPECT_EQ(history.redo(), 1);
    EXPECT_TRUE(history.canRedo());
}

TEST(
    EditHistoryTest, ForgetsWhatWasUndoneAfterANewEdit
)
{
    auto history = historyOf(3);
    static_cast<void>(history.undo());
    history.record(7);
    EXPECT_FALSE(history.canRedo());
    EXPECT_EQ(history.undo(), 1);
}

TEST(
    EditHistoryTest, KeepsTheLatestStates
)
{
    constexpr auto most = static_cast<int>(History::mostStates);
    auto history = historyOf(most + 5);
    auto last = 0;

    while (history.canUndo())
    {
        last = history.undo();
    }

    EXPECT_EQ(last, 5);
}

TEST(
    EditHistoryTest, RecordsWithoutAFirstState
)
{
    History history;
    history.record(1);
    EXPECT_FALSE(history.canUndo());
    history.record(2);
    EXPECT_EQ(history.undo(), 1);
}
