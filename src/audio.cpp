#include "audio.hpp"
#include "bootlog.hpp"
#include <cstring>
#include <algorithm>

bool AudioEngine::loadWav(const std::string& path, WavClip& out) {
    SDL_AudioSpec spec;
    uint8_t* buf = nullptr;
    uint32_t len = 0;
    if (!SDL_LoadWAV(path.c_str(), &spec, &buf, &len)) {
        return false;
    }
    if (spec.freq != 48000 || spec.format != AUDIO_S16SYS || spec.channels != 2) {
        SDL_AudioCVT cvt;
        if (SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
                              AUDIO_S16SYS, 2, 48000) >= 0) {
            cvt.len = (int)len;
            cvt.buf = (Uint8*)SDL_malloc(len * cvt.len_mult);
            if (cvt.buf) {
                std::memcpy(cvt.buf, buf, len);
                if (SDL_ConvertAudio(&cvt) == 0) {
                    SDL_FreeWAV(buf);
                    out.data = cvt.buf;
                    out.len = (uint32_t)cvt.len_cvt;
                    return true;
                }
                SDL_free(cvt.buf);
            }
        }
    }
    out.data = buf;
    out.len = len;
    return true;
}

bool AudioEngine::init(const std::string& audioDir) {
    (void)audioDir;
    bootLogLine("AUDIO", "SDL_InitSubSystem(AUDIO) begin");
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        bootLogLine("AUDIO", "SDL_InitSubSystem(AUDIO) FAILED");
        return false;
    }
    bootLogLine("AUDIO", "SDL_InitSubSystem(AUDIO) done");

    SDL_AudioSpec want{};
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = &AudioEngine::audioCallback;
    want.userdata = this;

    SDL_AudioSpec have{};
    bootLogLine("AUDIO", "SDL_OpenAudioDevice begin");
    m_dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (m_dev == 0) {
        bootLogLine("AUDIO", "SDL_OpenAudioDevice FAILED");
        return false;
    }
    bootLogLine("AUDIO", "SDL_OpenAudioDevice done (device left paused, clips deferred)");
    return true;
}

bool AudioEngine::loadClips(const std::string& audioDir) {
    if (m_dev == 0 || m_clipsLoaded) return m_clipsLoaded;
    bootLogLine("AUDIO", (std::string("loadClips begin dir=") + audioDir).c_str());
    loadWav(audioDir + "/bgm.wav", m_bgm);
    bootLogLine("AUDIO", "bgm.wav loaded");
    loadWav(audioDir + "/sfx_move.wav", m_sfx[(int)SfxId::Move]);
    loadWav(audioDir + "/sfx_tab.wav", m_sfx[(int)SfxId::Tab]);
    loadWav(audioDir + "/sfx_select.wav", m_sfx[(int)SfxId::Select]);
    loadWav(audioDir + "/sfx_back.wav", m_sfx[(int)SfxId::Back]);
    loadWav(audioDir + "/sfx_success.wav", m_sfx[(int)SfxId::Success]);
    loadWav(audioDir + "/sfx_error.wav", m_sfx[(int)SfxId::Error]);
    bootLogLine("AUDIO", "all clips loaded, unpausing device");
    m_clipsLoaded = true;
    SDL_PauseAudioDevice(m_dev, 0);
    return true;
}

void AudioEngine::shutdown() {
    bootLogLine("AUDIO", "shutdown begin");
    if (m_dev != 0) {
        // Pause first so the AX callback thread is idle before closing;
        // closing a running device is the blocking/deadlock-prone path.
        SDL_PauseAudioDevice(m_dev, 1);
        bootLogLine("AUDIO", "device paused, closing");
        SDL_CloseAudioDevice(m_dev);
        m_dev = 0;
        bootLogLine("AUDIO", "device closed");
    }
    m_clipsLoaded = false;
    if (m_bgm.data) { SDL_FreeWAV(m_bgm.data); m_bgm.data = nullptr; }
    for (int i = 0; i < (int)SfxId::Count; ++i) {
        if (m_sfx[i].data) { SDL_FreeWAV(m_sfx[i].data); m_sfx[i].data = nullptr; }
    }
    bootLogLine("AUDIO", "shutdown done");
}

void AudioEngine::playSfx(SfxId id) {
    if (m_dev == 0) return;
    const WavClip& clip = m_sfx[(int)id];
    if (!clip.data || clip.len == 0) return;

    SDL_LockAudioDevice(m_dev);
    for (auto& v : m_voices) {
        if (!v.active) {
            v.clip = &clip;
            v.pos = 0;
            v.active = true;
            SDL_UnlockAudioDevice(m_dev);
            return;
        }
    }
    // Overwrite voice 0 if all busy
    m_voices[0].clip = &clip;
    m_voices[0].pos = 0;
    m_voices[0].active = true;
    SDL_UnlockAudioDevice(m_dev);
}

void AudioEngine::toggleBgmMute() {
    if (m_dev == 0) return;
    SDL_LockAudioDevice(m_dev);
    m_bgmMuted = !m_bgmMuted;
    SDL_UnlockAudioDevice(m_dev);
}

void AudioEngine::audioCallback(void* userdata, Uint8* stream, int len) {
    AudioEngine* self = static_cast<AudioEngine*>(userdata);
    std::memset(stream, 0, (size_t)len);

    int16_t* out = reinterpret_cast<int16_t*>(stream);
    int samples = len / (int)sizeof(int16_t);

    // 1. Mix looping BGM
    if (!self->m_bgmMuted && self->m_bgm.data && self->m_bgm.len >= 4) {
        const int16_t* bgm = reinterpret_cast<const int16_t*>(self->m_bgm.data);
        uint32_t bgmSamples = self->m_bgm.len / 2;
        uint32_t pos = self->m_bgmPos;
        for (int i = 0; i < samples; ++i) {
            int32_t s = (int32_t)out[i] + ((int32_t)bgm[pos] * 7) / 10;
            out[i] = (int16_t)std::max(-32768, std::min(32767, s));
            pos++;
            if (pos >= bgmSamples) pos = 0;
        }
        self->m_bgmPos = pos;
    }

    // 2. Mix active SFX voices
    for (auto& v : self->m_voices) {
        if (!v.active || !v.clip || !v.clip->data) continue;
        const int16_t* sfx = reinterpret_cast<const int16_t*>(v.clip->data);
        uint32_t totalSamples = v.clip->len / 2;
        for (int i = 0; i < samples; ++i) {
            if (v.pos >= totalSamples) {
                v.active = false;
                break;
            }
            int32_t s = (int32_t)out[i] + (int32_t)sfx[v.pos++];
            out[i] = (int16_t)std::max(-32768, std::min(32767, s));
        }
    }
}
