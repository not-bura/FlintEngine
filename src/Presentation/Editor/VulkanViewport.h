#pragma once
#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Values.h"

#include "Layout.h"
#include "Presentation/Scene/Viewport.h"
#include <map>

namespace FlintEngine::Editor
{
    class ViewCanvas;

    struct ScenePlayback
    {
        SceneSession scene = SceneSession::Empty();
        Runtime::ViewportState world;
        bool paused = false;
        ui8 generation = 0;
        ui8 steps = 0;

        void Command(PlaybackCommand command, const SceneSession& source);
        void Advance(float seconds);
        SceneSession& Current(SceneSession& edit)
        {
            return scene.Active() ? scene : edit;
        }
    };

    class VulkanViewport
    {
    private:
        HWND m_window = nullptr;
        FlintStd::unique_ptr<Runtime::Viewport> m_runtime;
        FlintStd::shared_ptr<const UI::Definition> m_view;
        FlintStd::unique_ptr<ViewCanvas> m_canvas;
        UI::Rect m_bounds{ 0, 0, 0, 0 };
        RECT m_outline{ 0, 0, 0, 0 };
        UTF8Text m_snapshot;
        ui8 m_generation = 0;
        ui8 m_steps = 0;
        ui8 m_last = 0;
        ui8 m_frames = 0;
        bool m_isPreview = false;
        bool m_playing = false;
        ScenePlayback* m_playback = nullptr;
        bool m_paused = false;
        bool m_dirty = true;
        bool m_visible = false;
        bool m_failed = false;
        FlintStd::function<void(size)> m_select;
        FlintStd::function<void(const UTF8Text&)> m_error;

        static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM key, LPARAM data);
        void Draw(float seconds);
        void Fail(const FlintStd::exception& error);

    public:
        VulkanViewport(HWND parent, bool isPreview, FlintStd::function<void(size)> select,
                       FlintStd::function<void(const UTF8Text&)> error);
        ~VulkanViewport();
        VulkanViewport(const VulkanViewport&) = delete;
        VulkanViewport& operator = (const VulkanViewport&) = delete;
        void Sync(UI::Rect bounds, const SceneSession& scene, ScenePlayback& playback,
                  FlintStd::shared_ptr<const UI::Definition> view = {});
        void Tick(float seconds);
        void RevealDropOutline(UI::Rect preview);
        ui8 Frames() const
        {
            return m_frames;
        }
        HWND Handle() const
        {
            return m_window;
        }
    };
}
