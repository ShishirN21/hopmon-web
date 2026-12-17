#pragma once

#include <SDL.h>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class JSoundList {
public:
    JSoundList();
    ~JSoundList();

    bool Create();
    void CreateSound(uint16_t resId, int count);
    void Play(uint16_t resId, uint8_t volume, int loop);
    void Stop(uint16_t resId);
    void StopAll();

private:
    struct SoundData {
        std::vector<int16_t> samples;
    };
    struct Voice {
        uint16_t resId = 0;
        const std::vector<int16_t>* samples = nullptr;
        size_t pos = 0;
        float gain = 1.0f;
        bool loop = false;
        bool active = false;
    };

    SDL_AudioDeviceID m_dev = 0;
    std::mutex m_mutex;
    std::unordered_map<uint16_t, SoundData> m_sounds;
    std::vector<Voice> m_voices;

    static void AudioCallback(void* userdata, uint8_t* stream, int len);
    void Mix(int16_t* out, int frameCount);
};

class JMidiList {
public:
    JMidiList();
    ~JMidiList();

    void Append(const std::string& filename);
    void Play(int index);
    void Replay();
    void Pause();
    void Resume();
    void Stop();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    std::vector<std::string> m_files;
    int m_currentIndex = -1;
    bool m_paused = false;

    void StartCurrentFromZero();
};
