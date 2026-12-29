#pragma once
#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <cstdint>

enum class SfxId {
    Move = 0,
    Tab,
    Select,
    Back,
    Success,
    Error,
    Count
};

struct WavClip {
    uint8_t* data = nullptr;
    uint32_t len = 0;
};

struct ActiveVoice {
    const WavClip* clip = nullptr;
    uint32_t pos = 0;
    bool active = false;
};

class AudioEngine {
public:
    // Opens the audio device only (kept paused). WAV decoding/loading is
    // deferred to loadClips() so a slow .wuhb romfs read can never block
    // the first frame from appearing on screen.
    bool init(const std::string& audioDir);
    bool loadClips(const std::string& audioDir);
    void shutdown();
    bool clipsLoaded() const { return m_clipsLoaded; }

    void playSfx(SfxId id);
    void toggleBgmMute();
    bool isBgmMuted() const { return m_bgmMuted; }

private:
    SDL_AudioDeviceID m_dev = 0;
    bool m_clipsLoaded = false;
    WavClip m_bgm;
    uint32_t m_bgmPos = 0;
    bool m_bgmMuted = false;

    WavClip m_sfx[(int)SfxId::Count];
    ActiveVoice m_voices[8];

    bool loadWav(const std::string& path, WavClip& out);
    static void audioCallback(void* userdata, Uint8* stream, int len);
};
