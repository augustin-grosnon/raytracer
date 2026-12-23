#include "raytracer/Viewer/Viewer.hpp"

#include "raytracer/Cpu/Surface.hpp"
#include "raytracer/Error.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/FlyCamera.hpp"
#include "raytracer/Viewer/LiveRenderer.hpp"
#include "raytracer/Viewer/Pages.hpp"
#include "raytracer/Viewer/PathView.hpp"
#include "raytracer/Viewer/Theme.hpp"
#include "raytracer/Viewer/Widgets.hpp"
#include "raytracer/Viewer/Window.hpp"
#include "raytracer/Viewer/Workspace.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <imgui.h>
#include <optional>
#include <string>
#include <utility>

namespace raytracer
{

namespace
{

constexpr auto railWidth = 56.0F;
constexpr auto pageWidth = 316.0F;
constexpr auto clickTolerance = 4.0F;
constexpr auto degreesPerPixel = 0.25F;

enum class Page : std::uint8_t
{
    Scenes,
    Camera,
    Light,
    Materials,
    Render,
    Paths
};

struct PageButton
{
    Icon icon;
    const char* name;
};

constexpr std::array pages{
    PageButton{.icon = Icon::Scenes, .name = "Scenes, 1"},
    PageButton{.icon = Icon::Camera, .name = "Camera, 2"},
    PageButton{.icon = Icon::Light, .name = "Light, 3"},
    PageButton{.icon = Icon::Material, .name = "Materials, 4"},
    PageButton{.icon = Icon::Render, .name = "Render, 5"},
    PageButton{.icon = Icon::Paths, .name = "Paths of light, 6"},
};

constexpr auto panelFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                            ImGuiWindowFlags_NoSavedSettings |
                            ImGuiWindowFlags_NoBringToFrontOnFocus;

// * draws the edges of the parts of the image that have a material.
class Outline
{
public:

    auto draw(
        const Explorer& explorer,
        const LiveFrame& frame,
        std::uint32_t material,
        const Canvas& canvas
    ) -> void
    {
        if (isStale_)
        {
            constexpr auto width = 640;
            const auto size = frame.pixels.size;
            map_ = explorer.materialMap(
                frame.camera,
                {.width = width, .height = std::max(1, width * size.height / size.width)}
            );
            material_.reset();
            isStale_ = false;
        }

        if (material_ != material)
        {
            material_ = material;
            texture_.update(edgesOf(static_cast<std::int32_t>(material)));
        }

        canvas.list->AddImage(
            static_cast<ImTextureID>(texture_.id()),
            canvas.corner,
            {canvas.corner.x + canvas.size.x, canvas.corner.y + canvas.size.y},
            {0, 0},
            {1, 1},
            colorOf(palette::lit)
        );
    }

    auto forget() -> void
    {
        isStale_ = true;
    }

private:

    [[nodiscard]] auto edgesOf(
        std::int32_t material
    ) const -> Image<Rgba8>
    {
        Image<Rgba8> edges(map_.size);
        const auto [width, height] = map_.size;

        for (auto y = 0; y < height; ++y)
        {
            for (auto x = 0; x < width; ++x)
            {
                const auto isInside = map_[x, y] == material;
                const auto differs = [&](int column, int row) -> bool {
                    return column >= 0 && row >= 0 && column < width && row < height &&
                           (map_[column, row] == material) != isInside;
                };
                const auto isEdge = differs(x - 1, y) || differs(x + 1, y) || differs(x, y - 1) ||
                                    differs(x, y + 1);
                edges[x, y] = {255, 255, 255, static_cast<std::uint8_t>(isEdge ? 255 : 0)};
            }
        }

        return edges;
    }

    Image<std::int32_t> map_;
    std::optional<std::uint32_t> material_;
    Texture2D texture_;
    bool isStale_ = true;
};

class Viewer
{
public:

    explicit Viewer(
        const ViewRequest& request
    )
        : window_("Raytracer")
        , live_(request.device, Window::wake)
        , workspace_(request, live_)
    {
    }

    ~Viewer()
    {
        // * the threads may need a moment to stop.
        window_.hide();
    }

    Viewer(const Viewer&) = delete;

    Viewer(Viewer&&) = delete;

    auto operator=(const Viewer&) -> Viewer& = delete;

    auto operator=(Viewer&&) -> Viewer& = delete;

    auto run() -> void
    {
        while (window_.isOpen())
        {
            window_.beginFrame();
            workspace_.reloadIfChanged();

            if (const auto file = window_.takeDroppedFile())
            {
                workspace_.openFile(*file);
            }

            takeFrame();
            followScene();
            useKeys();
            drawRail();
            drawPage();
            drawPicture();
            drawNotice();
            window_.setTitle(workspace_.name() + " | Raytracer");

            if (paths_.isAnimated() || isFlying_)
            {
                window_.stayAwake();
            }

            window_.endFrame();
        }
    }

private:

    auto takeFrame() -> void
    {
        if (auto frame = live_.takeFrame())
        {
            texture_.update(frame->pixels);
            outline_.forget();
            const auto isWhole = !frame->isMoving;
            pages_.thumbnails().setPaused(frame->isMoving);

            if (!paths_.isActive() && isWhole)
            {
                picture_ = frame->pixels;
            }

            frame_ = std::move(*frame);
        }
    }

    auto followScene() -> void
    {
        if (knownFile_ != workspace_.fileNumber())
        {
            knownFile_ = workspace_.fileNumber();
            selection_ = {};
            picture_ = {};
            isWaitingForPaths_ = page_ == Page::Paths;
        }

        // * the film shows the picture of the new scene, so the paths wait for it.
        if (isWaitingForPaths_ && frame_.file == knownFile_ && !picture_.pixels.empty())
        {
            isWaitingForPaths_ = false;
            paths_.enter(workspace_, picture_);
        }
    }

    auto show(
        Page page
    ) -> void
    {
        isPageShown_ = page != page_ || !isPageShown_;

        if (page == std::exchange(page_, page))
        {
            return;
        }

        selection_.isPickingFocus = false;

        if (page == Page::Paths)
        {
            isWaitingForPaths_ = true;
        }
        else
        {
            isWaitingForPaths_ = false;
            paths_.leave(workspace_);
        }
    }

    auto useKeys() -> void
    {
        isFlying_ = false;

        if (ImGui::GetIO().WantTextInput)
        {
            return;
        }

        for (auto index = std::size_t{0}; index < pages.size(); ++index)
        {
            const auto key = ImGuiKey_1 + static_cast<int>(index);

            if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(key), false))
            {
                show(static_cast<Page>(index));
            }
        }

        const auto arrows = static_cast<int>(ImGui::IsKeyPressed(ImGuiKey_RightArrow)) -
                            static_cast<int>(ImGui::IsKeyPressed(ImGuiKey_LeftArrow));

        if (arrows != 0 && paths_.isActive())
        {
            paths_.step(arrows);
        }
        else if (arrows != 0)
        {
            workspace_.openNext(arrows);
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Tab, false))
        {
            isPanelHidden_ = !isPanelHidden_;
        }

        if (ImGui::IsKeyPressed(ImGuiKey_R, false))
        {
            workspace_.resetCamera();
        }

        if (ImGui::IsKeyPressed(ImGuiKey_P, false))
        {
            workspace_.saveImage();
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            dismiss();
        }

        fly();
    }

    auto dismiss() -> void
    {
        if (selection_.isPickingFocus)
        {
            selection_.isPickingFocus = false;
        }
        else if (selection_.material)
        {
            selection_.material.reset();
        }
        else if (page_ == Page::Paths)
        {
            show(Page::Scenes);
        }
        else
        {
            window_.close();
        }
    }

    auto fly() -> void
    {
        const auto axis = [](ImGuiKey forward, ImGuiKey backward) -> float {
            return static_cast<float>(ImGui::IsKeyDown(forward)) -
                   static_cast<float>(ImGui::IsKeyDown(backward));
        };
        const Vec3 wanted{
            axis(ImGuiKey_D, ImGuiKey_A),
            axis(ImGuiKey_Space, ImGuiKey_LeftCtrl),
            axis(ImGuiKey_W, ImGuiKey_S),
        };

        // * starts and stops smoothly.
        const auto elapsed = std::min(ImGui::GetIO().DeltaTime, 0.1F);
        const auto blend = 1 - std::exp(-elapsed * 14);
        velocity_ += (wanted - velocity_) * blend;

        if (wanted == Vec3{} && dot(velocity_, velocity_) < 1e-3F)
        {
            velocity_ = {};
            return;
        }

        isFlying_ = true;
        activeCamera().move(velocity_ * (workspace_.speed() * elapsed));
        applyCamera();
    }

    [[nodiscard]] auto activeCamera() -> FlyCamera&
    {
        return paths_.isActive() ? paths_.observer() : workspace_.camera();
    }

    auto applyCamera() -> void
    {
        if (paths_.isActive())
        {
            paths_.applyObserver(workspace_);
        }
        else
        {
            workspace_.applyCamera();
        }
    }

    auto drawRail() -> void
    {
        if (isPanelHidden_)
        {
            return;
        }

        const auto height = ImGui::GetIO().DisplaySize.y;
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({scaled(railWidth), height});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {scaled(10), scaled(12)});
        ImGui::PushStyleColor(ImGuiCol_WindowBg, palette::ground);

        if (ImGui::Begin("rail", nullptr, panelFlags))
        {
            for (auto index = std::size_t{0}; index < pages.size(); ++index)
            {
                const auto page = static_cast<Page>(index);
                const auto& [icon, name] = pages[index];

                if (iconButton(name, icon, name, page == page_ && isPageShown_))
                {
                    show(page);
                }
            }
        }

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
    }

    auto drawPage() -> void
    {
        selection_.hovered.reset();

        if (isPanelHidden_ || !isPageShown_)
        {
            return;
        }

        const auto height = ImGui::GetIO().DisplaySize.y;
        ImGui::SetNextWindowPos({scaled(railWidth), 0});
        ImGui::SetNextWindowSize({scaled(pageWidth), height});

        if (ImGui::Begin("page", nullptr, panelFlags))
        {
            const auto footer = ImGui::GetTextLineHeight() + scaled(18);

            if (ImGui::BeginChild("content", {0, -footer}))
            {
                drawPageContent();
            }

            ImGui::EndChild();
            drawStatus();
        }

        ImGui::End();
    }

    auto drawPageContent() -> void
    {
        switch (page_)
        {
        case Page::Scenes:
            pages_.draw(workspace_);
            break;
        case Page::Camera:
            drawCameraPage(workspace_, selection_);
            break;
        case Page::Light:
            drawLightPage(workspace_);
            break;
        case Page::Materials:
            drawMaterialsPage(workspace_, selection_);
            break;
        case Page::Render:
            drawRenderPage(workspace_);
            break;
        case Page::Paths:
            if (paths_.isActive())
            {
                paths_.drawPage(workspace_);
            }
            break;
        }
    }

    auto drawStatus() -> void
    {
        const auto device = live_.device();
        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetTextLineHeight() - scaled(14));

        if (!device.error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, palette::danger);
            ImGui::TextUnformatted(device.error.c_str());
            ImGui::PopStyleColor();
            tooltip(device.error);
            return;
        }

        if (frame_.isMoving && frame_.framesPerSecond > 0)
        {
            mutedText(std::format("{:.0f} images per second", frame_.framesPerSecond));
        }
        else if (!frame_.isMoving)
        {
            mutedText(
                std::format("{} of {} samples", frame_.samples, workspace_.scene().settings.samples)
            );
        }
        else
        {
            ImGui::NewLine();
        }

        if (device.isCompiling)
        {
            const std::string text = "GPU starting";
            const auto width = ImGui::CalcTextSize(text.c_str()).x;
            ImGui::SameLine(ImGui::GetWindowWidth() - width - scaled(16));
            ImGui::PushStyleColor(ImGuiCol_Text, palette::lit);
            ImGui::TextUnformatted(text.c_str());
            ImGui::PopStyleColor();
            tooltip("The CPU renders until the GPU program is ready");
        }
    }

    auto drawPicture() -> void
    {
        const auto& display = ImGui::GetIO().DisplaySize;
        const auto left =
            isPanelHidden_ ? 0.0F : scaled(railWidth + (isPageShown_ ? pageWidth : 0.0F));
        ImGui::SetNextWindowPos({left, 0});
        ImGui::SetNextWindowSize({std::max(1.0F, display.x - left), display.y});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleColor(ImGuiCol_WindowBg, palette::ground);

        if (ImGui::Begin("picture", nullptr, panelFlags) && texture_.id() != 0)
        {
            const auto area = ImGui::GetContentRegionAvail();
            paths_.setArea(
                workspace_,
                {.width = std::max(1, static_cast<int>(area.x)),
                 .height = std::max(1, static_cast<int>(area.y))}
            );
            const auto [width, height] = frame_.pixels.size;
            const auto scale =
                std::min(area.x / static_cast<float>(width), area.y / static_cast<float>(height));
            const ImVec2 size{
                std::max(1.0F, std::round(static_cast<float>(width) * scale)),
                std::max(1.0F, std::round(static_cast<float>(height) * scale)),
            };
            const auto origin = ImGui::GetCursorScreenPos();
            const Canvas canvas{
                .list = ImGui::GetWindowDrawList(),
                .corner =
                    {origin.x + std::round((area.x - size.x) / 2),
                     origin.y + std::round((area.y - size.y) / 2)},
                .size = size,
            };
            const ImVec2 end{canvas.corner.x + size.x, canvas.corner.y + size.y};
            canvas.list->AddImage(static_cast<ImTextureID>(texture_.id()), canvas.corner, end);

            if (frame_.file == workspace_.fileNumber())
            {
                if (paths_.isActive())
                {
                    paths_.drawPaths(workspace_, frame_.camera, canvas);
                }

                navigate(canvas, area);
                drawOutline(canvas);
            }

            drawProgress(canvas);
        }

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
    }

    auto drawProgress(
        const Canvas& canvas
    ) const -> void
    {
        if (frame_.isMoving || frame_.progress >= 1)
        {
            return;
        }

        const auto bottom = canvas.corner.y + canvas.size.y;
        canvas.list->AddRectFilled(
            {canvas.corner.x, bottom - scaled(2)},
            {canvas.corner.x + (canvas.size.x * frame_.progress), bottom},
            colorOf(palette::lit)
        );
    }

    auto navigate(
        const Canvas& canvas, ImVec2 area
    ) -> void
    {
        ImGui::InvisibleButton(
            "view", area, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight
        );
        const auto& io = ImGui::GetIO();
        const auto isHovered = ImGui::IsItemHovered();

        if (ImGui::IsItemActive() && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0))
        {
            const auto isOrbiting = ImGui::IsMouseDown(ImGuiMouseButton_Right);
            const auto button = isOrbiting ? ImGuiMouseButton_Right : ImGuiMouseButton_Left;

            if (ImGui::IsMouseDragging(button, clickTolerance))
            {
                drag(isOrbiting || paths_.isActive());
            }
        }

        if (isHovered && io.MouseWheel != 0)
        {
            activeCamera().approach(std::pow(0.88F, io.MouseWheel));
            applyCamera();
        }

        const auto isClick =
            ImGui::IsItemDeactivated() && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
            io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < clickTolerance * clickTolerance;

        if (isClick)
        {
            click(canvas, io.MousePos);
        }

        if (isHovered && (page_ == Page::Materials || selection_.isPickingFocus))
        {
            point(canvas, io.MousePos);
        }
    }

    auto drag(
        bool isOrbiting
    ) -> void
    {
        const auto delta = ImGui::GetIO().MouseDelta;

        if (isOrbiting)
        {
            activeCamera().orbit(delta.x * degreesPerPixel, -delta.y * degreesPerPixel);
        }
        else
        {
            const auto perPixel =
                activeCamera().camera().fieldOfView / ImGui::GetIO().DisplaySize.y;
            activeCamera().turn(-delta.x * perPixel, delta.y * perPixel);
        }

        applyCamera();
    }

    [[nodiscard]] auto surfaceAt(
        const Canvas& canvas, ImVec2 mouse
    ) -> std::optional<Surface>
    {
        const auto* const explorer = workspace_.explorer();
        const Vec2 pixel{.x = mouse.x - canvas.corner.x, .y = mouse.y - canvas.corner.y};
        const auto isInside =
            pixel.x >= 0 && pixel.y >= 0 && pixel.x < canvas.size.x && pixel.y < canvas.size.y;
        return explorer != nullptr && isInside
                   ? explorer->look(frame_.camera, canvas.extent(), pixel)
                   : std::nullopt;
    }

    auto point(
        const Canvas& canvas, ImVec2 mouse
    ) -> void
    {
        const auto surface = surfaceAt(canvas, mouse);

        if (surface)
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            pointed_ = surface->material;
        }
    }

    auto click(
        const Canvas& canvas, ImVec2 mouse
    ) -> void
    {
        if (paths_.isActive())
        {
            paths_.click(workspace_, frame_.camera, canvas, mouse);
            return;
        }

        const auto surface = surfaceAt(canvas, mouse);

        if (selection_.isPickingFocus)
        {
            if (surface)
            {
                auto& lens = workspace_.camera().lens();
                const auto forward = normalize(lens.target - lens.position);
                lens.focusDistance = dot(surface->point - lens.position, forward);
                workspace_.applyCamera();
            }

            selection_.isPickingFocus = false;
            return;
        }

        if (!surface)
        {
            selection_.material.reset();
            return;
        }

        if (page_ != Page::Materials || !isPageShown_)
        {
            show(Page::Materials);
        }

        selection_.material = surface->material;
    }

    auto drawOutline(
        const Canvas& canvas
    ) -> void
    {
        const auto pointed = std::exchange(pointed_, std::nullopt);
        const auto shown = selection_.hovered ? selection_.hovered : pointed;
        const auto* const explorer = workspace_.explorer();

        if (page_ == Page::Materials && shown && explorer != nullptr && !frame_.isMoving)
        {
            outline_.draw(*explorer, frame_, *shown, canvas);
        }
    }

    auto drawNotice() const -> void
    {
        const auto& notice = workspace_.notice();

        if (Workspace::Clock::now() > notice.end)
        {
            return;
        }

        const auto& display = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos({display.x - scaled(20), scaled(20)}, 0, {1, 0});
        ImGui::SetNextWindowSizeConstraints({0, 0}, {scaled(520), display.y});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, scaled(4));

        if (ImGui::Begin(
                "notice",
                nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                    ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                    ImGuiWindowFlags_NoFocusOnAppearing
            ))
        {
            ImGui::PushStyleColor(ImGuiCol_Text, notice.isError ? palette::danger : palette::text);
            ImGui::PushTextWrapPos(scaled(480));
            ImGui::TextUnformatted(notice.text.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }

    Window window_;
    LiveRenderer live_;
    Workspace workspace_;
    ScenesPage pages_;
    PathView paths_;
    Outline outline_;
    Texture2D texture_;
    LiveFrame frame_;
    Image<Rgba8> picture_;
    Selection selection_;
    std::optional<std::uint32_t> pointed_;
    Vec3 velocity_;
    std::uint64_t knownFile_ = 0;
    Page page_ = Page::Scenes;
    bool isPageShown_ = true;
    bool isPanelHidden_ = false;
    bool isWaitingForPaths_ = false;
    bool isFlying_ = false;
};

} // namespace

auto view(
    const ViewRequest& request
) -> Result<void>
{
    Viewer(request).run();
    return {};
}

} // namespace raytracer
