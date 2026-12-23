#ifndef RAYTRACER_VIEWER_THEME_HPP
#define RAYTRACER_VIEWER_THEME_HPP

#include <imgui.h>

namespace raytracer
{

// * the grey of a photo studio, and the color of a tungsten lamp for what is lit.
namespace palette
{

inline constexpr ImVec4 ground{0.075F, 0.078F, 0.082F, 1};
inline constexpr ImVec4 panel{0.110F, 0.114F, 0.120F, 1};
inline constexpr ImVec4 raised{0.165F, 0.171F, 0.180F, 1};
inline constexpr ImVec4 hovered{0.215F, 0.222F, 0.233F, 1};
inline constexpr ImVec4 line{0.250F, 0.258F, 0.270F, 1};
inline constexpr ImVec4 text{0.925F, 0.925F, 0.915F, 1};
inline constexpr ImVec4 muted{0.640F, 0.650F, 0.665F, 1};
inline constexpr ImVec4 lit{0.945F, 0.690F, 0.300F, 1};
inline constexpr ImVec4 onLit{0.120F, 0.085F, 0.030F, 1};
inline constexpr ImVec4 danger{0.900F, 0.380F, 0.330F, 1};

} // namespace palette

[[nodiscard]] auto colorOf(const ImVec4& color, float opacity = 1) -> ImU32;

auto applyTheme(float scale) -> void;

// * a length of the design in pixels of this screen.
[[nodiscard]] auto scaled(float length) -> float;

[[nodiscard]] auto headingFont() -> ImFont*;

} // namespace raytracer

#endif // RAYTRACER_VIEWER_THEME_HPP
