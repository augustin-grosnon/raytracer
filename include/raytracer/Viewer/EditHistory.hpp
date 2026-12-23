#ifndef RAYTRACER_VIEWER_EDITHISTORY_HPP
#define RAYTRACER_VIEWER_EDITHISTORY_HPP

#include <algorithm>
#include <cstddef>
#include <deque>
#include <iterator>
#include <utility>

namespace raytracer
{

template <typename State> class EditHistory
{
public:

    static constexpr auto mostStates = std::size_t{100};

    auto restart(
        State first
    ) -> void
    {
        states_.clear();
        states_.push_back(std::move(first));
        current_ = 0;
    }

    auto record(
        State state
    ) -> void
    {
        const auto kept = std::min(current_ + 1, states_.size());
        states_.erase(std::next(states_.begin(), static_cast<std::ptrdiff_t>(kept)), states_.end());
        states_.push_back(std::move(state));

        if (states_.size() > mostStates)
        {
            states_.pop_front();
        }

        current_ = states_.size() - 1;
    }

    [[nodiscard]] auto canUndo() const -> bool
    {
        return current_ > 0;
    }

    [[nodiscard]] auto canRedo() const -> bool
    {
        return current_ + 1 < states_.size();
    }

    auto undo() -> const State&
    {
        return states_[--current_];
    }

    auto redo() -> const State&
    {
        return states_[++current_];
    }

private:

    std::deque<State> states_;
    std::size_t current_ = 0;
};

} // namespace raytracer

#endif // RAYTRACER_VIEWER_EDITHISTORY_HPP
