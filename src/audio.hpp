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
    bool init(const std::string& audioDir);
    void shutdown();

    void playSfx(SfxId id);
    void toggleBgmMute();
    bool isBgmMuted() const { return m_bgmMuted; }

private:
    SDL_AudioDeviceID m_dev = 0;
    WavClip m_bgm;
    uint32_t m_bgmPos = 0;
    bool m_bgmMuted = false;

    WavClip m_sfx[(int)SfxId::Count];
    ActiveVoice m_voices[8];

    bool loadWav(const std::string& path, WavClip& out);
    static void audioCallback(void* userdata, Uint8* stream, int len);
};
