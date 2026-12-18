#pragma once
#include "Layout.h"
#include "Samples/SampleRuntime.h"
#include <map>

namespace FlintEngine::Editor
{
    struct GamePlayback
    {
        SceneSession scene = SceneSession::Empty();
        Samples::Simulation world;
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
        std::unique_ptr<Samples::SampleRuntime> m_runtime;
        UI::Rect m_bounds{};
        RECT m_outline{};
        UTF8Text m_snapshot;
        ui8 m_generation = 0;
        ui8 m_steps = 0;
        ui8 m_last = 0;
        ui8 m_frames = 0;
        bool m_game = false;
        bool m_playing = false;
        GamePlayback* m_playback = nullptr;
        bool m_paused = false;
        bool m_dirty = true;
        bool m_visible = false;
        bool m_failed = false;
        int m_mode = 0;
        std::function<void(size)> m_select;
        std::function<void(const UTF8Text&)> m_error;

        static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM key, LPARAM data);
        void Draw(float seconds);
        void Fail(const std::exception& error);

    public:
        VulkanViewport(HWND parent, bool game, std::function<void(size)> select,
                       std::function<void(const UTF8Text&)> error);
        ~VulkanViewport();
        VulkanViewport(const VulkanViewport&) = delete;
        VulkanViewport& operator=(const VulkanViewport&) = delete;
        void Sync(UI::Rect bounds, const SceneSession& scene, GamePlayback& playback);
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
