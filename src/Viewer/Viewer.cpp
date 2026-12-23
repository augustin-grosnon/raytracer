#include "raytracer/Viewer/Viewer.hpp"

#include "raytracer/Error.hpp"
#include "raytracer/Image/Extent.hpp"
#include "raytracer/Image/Image.hpp"
#include "raytracer/Math/Vec3.hpp"
#include "raytracer/Render/CameraRays.hpp"
#include "raytracer/Scene/Camera.hpp"
#include "raytracer/Scene/Material.hpp"
#include "raytracer/Scene/SceneObject.hpp"
#include "raytracer/Viewer/Explorer.hpp"
#include "raytracer/Viewer/FlyCamera.hpp"
#include "raytracer/Viewer/Handles.hpp"
#include "raytracer/Viewer/KeyMap.hpp"
#include "raytracer/Viewer/Keyboard.hpp"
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
#include <filesystem>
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
constexpr auto handleLength = 96.0F;
constexpr auto handleTolerance = 9.0F;
constexpr auto fasterFactor = 4.0F;

enum class Page : std::uint8_t
{
    Scenes,
    Camera,
    Light,
    Objects,
    Render,
    Paths,
    Controls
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
    PageButton{.icon = Icon::Material, .name = "Objects, 4"},
    PageButton{.icon = Icon::Render, .name = "Render, 5"},
    PageButton{.icon = Icon::Paths, .name = "Paths of light, 6"},
    PageButton{.icon = Icon::Keys, .name = "Controls, 7"},
};

constexpr auto panelFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                            ImGuiWindowFlags_NoSavedSettings |
                            ImGuiWindowFlags_NoBringToFrontOnFocus;

class Outline
{
public:

    struct Target
    {
        std::uint32_t index = 0;
        bool isObject = false;

        friend auto operator==(const Target&, const Target&) -> bool = default;
    };

    auto draw(
        const Explorer& explorer, const LiveFrame& frame, const Target& target, const Canvas& canvas
    ) -> void
    {
        if (isStale_)
        {
            constexpr auto width = 640;
            const auto size = frame.pixels.size;
            map_ = explorer.map(
                frame.camera,
                {.width = width, .height = std::max(1, width * size.height / size.width)}
            );
            target_.reset();
            isStale_ = false;
        }

        if (target_ != target)
        {
            target_ = target;
            texture_.update(edgesOf(
                target.isObject ? map_.objects : map_.materials,
                static_cast<std::int32_t>(target.index)
            ));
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

    [[nodiscard]] static auto edgesOf(
        const Image<std::int32_t>& map, std::int32_t chosen
    ) -> Image<Rgba8>
    {
        Image<Rgba8> edges(map.size);
        const auto [width, height] = map.size;

        for (auto y = 0; y < height; ++y)
        {
            for (auto x = 0; x < width; ++x)
            {
                const auto isInside = map[x, y] == chosen;
                const auto differs = [&](int column, int row) -> bool {
                    return column >= 0 && row >= 0 && column < width && row < height &&
                           (map[column, row] == chosen) != isInside;
                };
                const auto isEdge = differs(x - 1, y) || differs(x + 1, y) || differs(x, y - 1) ||
                                    differs(x, y + 1);
                edges[x, y] = {255, 255, 255, static_cast<std::uint8_t>(isEdge ? 255 : 0)};
            }
        }

        return edges;
    }

    Explorer::Map map_;
    std::optional<Target> target_;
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
        , keys_(savedKeys())
        , live_(request.device, Window::wake)
        , workspace_(request, live_)
    {
    }

    ~Viewer()
    {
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
                openDropped(*file);
            }

            takeFrame();
            followScene();
            useKeys();
            drawRail();
            forgetOldSelection();
            drawPage();
            drawPicture();
            drawNotice();
            window_.setTitle(workspace_.name() + " | Raytracer");

            if (!ImGui::IsAnyItemActive())
            {
                workspace_.recordEdits();
            }

            if (paths_.isAnimated() || isFlying_)
            {
                window_.stayAwake();
            }

            window_.endFrame();
        }
    }

private:

    struct Grab
    {
        struct Hold
        {
            Handles handles;
            Handle handle = Handle::MoveX;
        };

        std::uint32_t object = 0;
        Placement start;
        Vec2 from;
        Vec3 point;
        std::optional<Hold> hold;
    };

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

        if (isWaitingForPaths_ && frame_.file == knownFile_ && !picture_.pixels.empty())
        {
            isWaitingForPaths_ = false;
            paths_.enter(workspace_, picture_);
        }
    }

    auto openDropped(
        const std::filesystem::path& file
    ) -> void
    {
        if (file.extension() == ".cfg")
        {
            workspace_.openFile(file);
        }
        else if (const auto object = workspace_.addMesh(file))
        {
            select(*object);
        }
    }

    auto select(
        std::uint32_t object
    ) -> void
    {
        if (page_ != Page::Objects || !isPageShown_)
        {
            show(Page::Objects);
        }

        selection_.object = object;
        selection_.material = workspace_.materialOf(object);
    }

    [[nodiscard]] auto movesObjects() const -> bool
    {
        return page_ == Page::Objects || page_ == Page::Light;
    }

    [[nodiscard]] auto canSelect(
        const Explorer::Sight& sight
    ) -> bool
    {
        const auto& material = workspace_.scene().materials[sight.surface.material];
        return !isPageShown_ || page_ != Page::Light || material.kind == MaterialKind::Light;
    }

    auto forgetOldSelection() -> void
    {
        const auto isObjectGone = selection_.object && !workspace_.hasObject(*selection_.object);
        const auto isMaterialGone =
            selection_.material && *selection_.material >= workspace_.scene().materials.size();

        if (isObjectGone || isMaterialGone)
        {
            selection_.object.reset();
            selection_.material.reset();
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

        if (controls_.isWaiting())
        {
            takeKey();
            return;
        }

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

        const auto step = static_cast<int>(isPressed(Action::Next, true)) -
                          static_cast<int>(isPressed(Action::Previous, true));

        if (step != 0 && paths_.isActive())
        {
            paths_.step(step);
        }
        else if (step != 0)
        {
            workspace_.openNext(step);
        }

        if (isPressed(Action::HidePanel))
        {
            isPanelHidden_ = !isPanelHidden_;
        }

        if (isPressed(Action::ResetCamera))
        {
            workspace_.resetCamera();
        }

        if (isPressed(Action::SaveImage))
        {
            workspace_.saveImage();
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            dismiss();
        }

        if (!ImGui::IsAnyItemActive())
        {
            useEditKeys();
        }

        fly();
    }

    auto takeKey() -> void
    {
        if (page_ != Page::Controls || !isPageShown_ || isPanelHidden_ ||
            ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            controls_.stopWaiting();
            return;
        }

        for (const auto& press : window_.keyPresses())
        {
            const auto isCtrl =
                ImGui::IsKeyPressed(ImGuiKey_LeftCtrl) || ImGui::IsKeyPressed(ImGuiKey_RightCtrl);

            if (!press.isRepeat && !isCtrl)
            {
                controls_.take(keys_, press.key);
                window_.release(press.key);
                return;
            }
        }
    }

    [[nodiscard]] auto isPressed(
        Action action, bool canRepeat = false
    ) const -> bool
    {
        return std::ranges::any_of(window_.keyPresses(), [&](const KeyPress& press) -> bool {
            return press.key == keys_.keyOf(action) && press.hasCtrl == needsCtrl(action) &&
                   (canRepeat || !press.isRepeat);
        });
    }

    auto useEditKeys() -> void
    {
        if (isPressed(Action::Undo, true))
        {
            ImGui::GetIO().KeyShift ? workspace_.redo() : workspace_.undo();
        }
        else if (
            page_ == Page::Objects && selection_.object && workspace_.hasObject(*selection_.object))
        {
            if (isPressed(Action::Delete))
            {
                workspace_.removeObject(*selection_.object);
            }
            else if (isPressed(Action::Duplicate))
            {
                if (const auto copy = workspace_.duplicateObject(*selection_.object))
                {
                    select(*copy);
                }
            }
        }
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
            selection_.object.reset();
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
        const auto isDown = [this](Action action) -> bool {
            return window_.isDown(keys_.keyOf(action));
        };
        const auto axis = [&](Action forward, Action backward) -> float {
            return static_cast<float>(isDown(forward)) - static_cast<float>(isDown(backward));
        };
        const auto wanted = ImGui::GetIO().KeyCtrl ? Vec3{}
                                                   : Vec3{
                                                         axis(Action::Right, Action::Left),
                                                         axis(Action::Up, Action::Down),
                                                         axis(Action::Forward, Action::Backward),
                                                     };

        const auto elapsed = std::min(ImGui::GetIO().DeltaTime, 0.1F);
        const auto blend = 1 - std::exp(-elapsed * 14);
        velocity_ += (wanted - velocity_) * blend;

        if (wanted == Vec3{} && dot(velocity_, velocity_) < 1e-3F)
        {
            velocity_ = {};
            return;
        }

        isFlying_ = true;
        const auto speed = workspace_.speed() * (isDown(Action::Faster) ? fasterFactor : 1);
        activeCamera().move(velocity_ * (speed * elapsed));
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

            drawHistory();
        }

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
    }

    auto drawHistory() -> void
    {
        const auto spacing = ImGui::GetStyle().ItemSpacing.y;
        const auto height = (2 * scaled(36)) + spacing + scaled(12);
        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - height);

        ImGui::BeginDisabled(!workspace_.canUndo());

        if (iconButton("undo", Icon::Undo, ("Undo, " + keysOf(keys_, Action::Undo)).c_str()))
        {
            workspace_.undo();
        }

        ImGui::EndDisabled();
        ImGui::BeginDisabled(!workspace_.canRedo());

        if (iconButton("redo", Icon::Redo, ("Redo, Shift " + keysOf(keys_, Action::Undo)).c_str()))
        {
            workspace_.redo();
        }

        ImGui::EndDisabled();
    }

    auto drawPage() -> void
    {
        selection_.hoveredMaterial.reset();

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
            drawLightPage(workspace_, selection_);
            break;
        case Page::Objects:
            drawObjectsPage(workspace_, selection_);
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
        case Page::Controls:
            controls_.draw(keys_);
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
                drawHandles(canvas);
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

        if (ImGui::IsItemActivated())
        {
            grab(canvas, io.MousePos);
        }

        if (ImGui::IsItemActive() && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0))
        {
            const auto isOrbiting = ImGui::IsMouseDown(ImGuiMouseButton_Right);
            const auto button = isOrbiting ? ImGuiMouseButton_Right : ImGuiMouseButton_Left;

            if (ImGui::IsMouseDragging(button, clickTolerance))
            {
                if (grabbed_ && !isOrbiting)
                {
                    dragObject(*grabbed_, canvas, io.MousePos);
                }
                else
                {
                    drag(isOrbiting || paths_.isActive());
                }
            }
        }

        if (isHovered && io.MouseWheel != 0)
        {
            activeCamera().approach(std::pow(0.88F, io.MouseWheel));
            applyCamera();
        }

        const auto isHolding = grabbed_ && grabbed_->hold;
        const auto isClick =
            !isHolding && ImGui::IsItemDeactivated() &&
            ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
            io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < clickTolerance * clickTolerance;

        if (isClick)
        {
            click(canvas, io.MousePos);
        }

        if (ImGui::IsItemDeactivated())
        {
            grabbed_.reset();
        }

        if (isHovered && (movesObjects() || selection_.isPickingFocus))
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

    [[nodiscard]] auto sightAt(
        const Canvas& canvas, ImVec2 mouse
    ) -> std::optional<Explorer::Sight>
    {
        const auto* const explorer = workspace_.explorer();
        const auto pixel = canvas.pixelAt(mouse);
        const auto isInside =
            pixel.x >= 0 && pixel.y >= 0 && pixel.x < canvas.size.x && pixel.y < canvas.size.y;

        if (explorer == nullptr || !isInside)
        {
            return std::nullopt;
        }

        auto sight = explorer->look(frame_.camera, canvas.extent(), pixel);

        // * the explorer can be a few edits late.
        if (sight && sight->object && !workspace_.hasObject(*sight->object))
        {
            sight->object.reset();
        }

        return sight;
    }

    [[nodiscard]] auto shownHandles(
        const Canvas& canvas
    ) -> std::optional<Handles>
    {
        const auto isShown = movesObjects() && !selection_.isPickingFocus && selection_.object &&
                             workspace_.hasObject(*selection_.object);

        if (!isShown)
        {
            return std::nullopt;
        }

        const auto& object = workspace_.scene().objects[*selection_.object];
        return Handles::around(
            object.center + object.placement.move,
            frame_.camera,
            canvas.extent(),
            scaled(handleLength)
        );
    }

    auto point(
        const Canvas& canvas, ImVec2 mouse
    ) -> void
    {
        if (const auto handles = shownHandles(canvas))
        {
            pointedHandle_ = handles->at(canvas.pixelAt(mouse), scaled(handleTolerance));

            if (pointedHandle_)
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                return;
            }
        }

        if (const auto sight = sightAt(canvas, mouse); sight && canSelect(*sight))
        {
            const auto isSelected = sight->object && sight->object == selection_.object;
            ImGui::SetMouseCursor(isSelected ? ImGuiMouseCursor_ResizeAll : ImGuiMouseCursor_Hand);
            pointed_ = sight->object;
        }
    }

    auto grab(
        const Canvas& canvas, ImVec2 mouse
    ) -> void
    {
        grabbed_.reset();

        const auto handles = shownHandles(canvas);

        if (!movesObjects() || !selection_.object || selection_.isPickingFocus)
        {
            return;
        }

        Grab grab{
            .object = *selection_.object,
            .start = workspace_.scene().objects[*selection_.object].placement,
            .from = canvas.pixelAt(mouse),
        };

        if (handles)
        {
            if (const auto handle = handles->at(grab.from, scaled(handleTolerance)))
            {
                grab.hold = {.handles = *handles, .handle = *handle};
                grabbed_ = std::move(grab);
                return;
            }
        }

        if (const auto sight = sightAt(canvas, mouse); sight && sight->object == selection_.object)
        {
            grab.point = sight->surface.point;
            grabbed_ = std::move(grab);
        }
    }

    auto dragObject(
        const Grab& grab, const Canvas& canvas, ImVec2 mouse
    ) -> void
    {
        if (!workspace_.hasObject(grab.object))
        {
            return;
        }

        auto& placement = workspace_.scene().objects[grab.object].placement;

        if (grab.hold)
        {
            const auto& [handles, handle] = *grab.hold;
            placement = handles.drag(handle, grab.start, grab.from, canvas.pixelAt(mouse));
            workspace_.applyPlacement(grab.object);
            return;
        }

        const auto& camera = frame_.camera;
        const auto place = canvas.pixelAt(mouse);

        if (!ImGui::GetIO().KeyShift)
        {
            if (const auto shift =
                    slideOnGround(camera, canvas.extent(), grab.point, grab.from, place))
            {
                placement.move = grab.start.move + *shift;
                workspace_.applyPlacement(grab.object);
            }

            return;
        }

        const auto ray = CameraRays::from(camera, canvas.extent()).through(place, {});
        const Vec3 up{0, 1, 0};
        const auto forward = normalize(camera.target - camera.position);
        const auto normal = forward - (up * dot(forward, up));
        const auto distance = dot(grab.point - ray.origin, normal) / dot(ray.direction, normal);

        if (!(distance > 0) || distance > workspace_.reach() * 4)
        {
            return;
        }

        const auto shift = ray.at(distance) - grab.point;
        placement.move = grab.start.move + (up * dot(shift, up));
        workspace_.applyPlacement(grab.object);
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

        const auto sight = sightAt(canvas, mouse);

        if (selection_.isPickingFocus)
        {
            if (sight)
            {
                auto& lens = workspace_.camera().lens();
                const auto forward = normalize(lens.target - lens.position);
                lens.focusDistance = dot(sight->surface.point - lens.position, forward);
                workspace_.applyCamera();
            }

            selection_.isPickingFocus = false;
            return;
        }

        if (!sight || !canSelect(*sight))
        {
            selection_.material.reset();
            selection_.object.reset();
            return;
        }

        if (!isPageShown_ || !movesObjects())
        {
            show(Page::Objects);
        }

        selection_.material = sight->surface.material;
        selection_.object = sight->object;
    }

    auto drawOutline(
        const Canvas& canvas
    ) -> void
    {
        const auto pointed = std::exchange(pointed_, std::nullopt);
        const auto object = pointed ? pointed : selection_.object;
        const auto* const explorer = workspace_.explorer();

        if (!movesObjects() || explorer == nullptr || frame_.isMoving)
        {
            return;
        }

        if (selection_.hoveredMaterial)
        {
            outline_.draw(*explorer, frame_, {.index = *selection_.hoveredMaterial}, canvas);
        }
        else if (object)
        {
            outline_.draw(*explorer, frame_, {.index = *object, .isObject = true}, canvas);
        }
    }

    auto drawHandles(
        const Canvas& canvas
    ) -> void
    {
        const auto pointed = std::exchange(pointedHandle_, std::nullopt);
        const auto handles = shownHandles(canvas);

        if (!handles)
        {
            return;
        }

        const auto held =
            grabbed_ && grabbed_->hold ? std::optional(grabbed_->hold->handle) : std::nullopt;
        const auto chosen = held ? held : pointed;
        const auto onScreen = [&](const Vec2& place) -> ImVec2 {
            return {canvas.corner.x + place.x, canvas.corner.y + place.y};
        };
        const auto stroke = [&](Handle handle, const auto& draw) -> void {
            draw(colorOf(palette::ground, 0.55F), scaled(4));
            draw(colorOf(chosen == handle ? palette::lit : palette::text), scaled(2));
        };
        auto& list = *canvas.list;
        const auto center = onScreen(handles->center());

        stroke(Handle::Turn, [&](ImU32 color, float width) -> void {
            for (const auto& place : handles->ring())
            {
                list.PathLineTo(onScreen(place));
            }

            list.PathStroke(color, ImDrawFlags_None, width);
        });

        for (const auto& [handle, name] :
             {std::pair{Handle::MoveX, "X"},
              std::pair{Handle::MoveY, "Y"},
              std::pair{Handle::MoveZ, "Z"}})
        {
            if (const auto& tip = handles->tip(handle))
            {
                const auto end = onScreen(*tip);
                stroke(handle, [&](ImU32 color, float width) -> void {
                    list.AddLine(center, end, color, width);
                    list.AddCircleFilled(end, scaled(3) + width, color);
                });
                list.AddText(
                    {end.x + scaled(8), end.y - (ImGui::GetTextLineHeight() / 2)},
                    colorOf(chosen == handle ? palette::lit : palette::text),
                    name
                );
            }
        }

        const auto corner = onScreen(handles->corner());
        stroke(Handle::Size, [&](ImU32 color, float width) -> void {
            const auto half = scaled(4) + width;
            list.AddRect(
                {corner.x - half, corner.y - half},
                {corner.x + half, corner.y + half},
                color,
                0,
                0,
                width
            );
        });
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
    KeyMap keys_;
    LiveRenderer live_;
    Workspace workspace_;
    ScenesPage pages_;
    ControlsPage controls_;
    PathView paths_;
    Outline outline_;
    Texture2D texture_;
    LiveFrame frame_;
    Image<Rgba8> picture_;
    Selection selection_;
    std::optional<std::uint32_t> pointed_;
    std::optional<Handle> pointedHandle_;
    std::optional<Grab> grabbed_;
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
