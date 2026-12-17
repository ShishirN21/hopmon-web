#include "audio.h"
#include "assets.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <fstream>
#else
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#endif
#include <algorithm>
#include <cstring>

static float g_sfxMasterGain = 1.0f;

#ifdef __EMSCRIPTEN__
extern "C" {
EMSCRIPTEN_KEEPALIVE void HopmonSetSfxVolume(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    g_sfxMasterGain = v;
}
}
#endif

JSoundList::JSoundList() = default;

JSoundList::~JSoundList() {
    if (m_dev != 0) {
        SDL_CloseAudioDevice(m_dev);
        m_dev = 0;
    }
}

bool JSoundList::Create() {
    SDL_AudioSpec want{}, have{};
    want.freq = 22050;
    want.format = AUDIO_S16LSB;
    want.channels = 2;
#ifdef __EMSCRIPTEN__
    want.samples = 1024;
#else
    want.samples = 512;
#endif
    want.callback = AudioCallback;
    want.userdata = this;
    m_dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (m_dev == 0) return false;
    m_voices.resize(32);
    SDL_PauseAudioDevice(m_dev, 0);
    return true;
}

void JSoundList::CreateSound(uint16_t resId, int /*count*/) {
    std::vector<uint8_t> raw;
    int freq = 0, ch = 0, bits = 0;
    if (!LoadWAV_PCM(resId, raw, freq, ch, bits)) return;

    SoundData sd;
    sd.samples.resize(raw.size() / sizeof(int16_t));
    std::memcpy(sd.samples.data(), raw.data(), raw.size());

    std::lock_guard<std::mutex> lock(m_mutex);
    m_sounds[resId] = std::move(sd);
}

void JSoundList::Play(uint16_t resId, uint8_t volume, int loop) {
    if (volume == 0 || m_dev == 0) return;
    if (volume > 100) volume = 100;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sounds.find(resId);
    if (it == m_sounds.end() || it->second.samples.empty()) return;

    // Match DirectSound buffer behavior: if count==1 sounds overlap/restart, reuse or grab free slot
    Voice* chosen = nullptr;
    for (auto& v : m_voices) {
        if (!v.active) { chosen = &v; break; }
    }
    if (!chosen) chosen = &m_voices[0];

    chosen->resId = resId;
    chosen->samples = &it->second.samples;
    chosen->pos = 0;
    chosen->gain = (float)volume / 100.0f;
    chosen->loop = (loop == 1);
    chosen->active = true;
}

void JSoundList::Stop(uint16_t resId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& v : m_voices) {
        if (v.active && v.resId == resId) v.active = false;
    }
}

void JSoundList::StopAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& v : m_voices) v.active = false;
}

void JSoundList::AudioCallback(void* userdata, uint8_t* stream, int len) {
    auto* self = static_cast<JSoundList*>(userdata);
    std::memset(stream, 0, (size_t)len);
    self->Mix(reinterpret_cast<int16_t*>(stream), len / (int)(sizeof(int16_t) * 2));
}

void JSoundList::Mix(int16_t* out, int frameCount) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<int32_t> accum((size_t)frameCount * 2, 0);

    for (auto& v : m_voices) {
        if (!v.active || !v.samples || v.samples->empty()) continue;
        const auto& s = *v.samples;
        size_t totalFrames = s.size() / 2;
        for (int i = 0; i < frameCount; ++i) {
            if (v.pos >= totalFrames) {
                if (v.loop) {
                    v.pos = 0;
                } else {
                    v.active = false;
                    break;
                }
            }
            accum[i * 2 + 0] += (int32_t)((float)s[v.pos * 2 + 0] * v.gain * g_sfxMasterGain);
            accum[i * 2 + 1] += (int32_t)((float)s[v.pos * 2 + 1] * v.gain * g_sfxMasterGain);
            ++v.pos;
        }
    }

    for (int i = 0; i < frameCount * 2; ++i) {
        int32_t val = accum[i];
        if (val > 32767) val = 32767;
        if (val < -32768) val = -32768;
        out[i] = (int16_t)val;
    }
}

#ifdef __EMSCRIPTEN__

struct JMidiList::Impl {
    bool loaded = false;
    bool playing = false;
    void Clear() {
        loaded = false;
        playing = false;
        EM_ASM({
            if (window.HopmonMidi) window.HopmonMidi.stop();
        });
    }
};

JMidiList::JMidiList() : m_impl(std::make_unique<Impl>()) {}

JMidiList::~JMidiList() {
    Stop();
}

void JMidiList::Append(const std::string& filename) {
    m_files.push_back(filename);
}

void JMidiList::StartCurrentFromZero() {
    m_impl->Clear();
    if (m_currentIndex < 0 || m_currentIndex >= (int)m_files.size()) return;

    std::string path = AssetPath("midi/" + m_files[m_currentIndex]);
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return;
    std::streamsize sz = f.tellg();
    if (sz <= 0) return;
    f.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes((size_t)sz);
    if (!f.read(reinterpret_cast<char*>(bytes.data()), sz)) return;

    m_impl->loaded = true;
    m_impl->playing = !m_paused;
    EM_ASM({
        if (window.HopmonMidi) {
            window.HopmonMidi.playBytes(HEAPU8.subarray($0, $0 + $1), $2 !== 0);
        }
    }, bytes.data(), (int)bytes.size(), m_paused ? 1 : 0);
}

void JMidiList::Play(int index) {
    if (index < 0 || index >= (int)m_files.size()) return;
    if (m_currentIndex == index) return;
    m_currentIndex = index;
    StartCurrentFromZero();
}

void JMidiList::Replay() {
    if (m_currentIndex >= 0) {
        if (m_impl->loaded) {
            m_impl->playing = !m_paused;
            EM_ASM({
                if (window.HopmonMidi) {
                    window.HopmonMidi.replay($0 !== 0);
                }
            }, m_paused ? 1 : 0);
        } else {
            StartCurrentFromZero();
        }
    }
}

void JMidiList::Pause() {
    m_paused = true;
    if (m_impl->playing) {
        m_impl->playing = false;
        EM_ASM({
            if (window.HopmonMidi) window.HopmonMidi.pause();
        });
    }
}

void JMidiList::Resume() {
    m_paused = false;
    if (m_impl->loaded && !m_impl->playing && m_currentIndex >= 0) {
        m_impl->playing = true;
        EM_ASM({
            if (window.HopmonMidi) window.HopmonMidi.resume();
        });
    }
}

void JMidiList::Stop() {
    m_currentIndex = -1;
    m_impl->Clear();
}

#else
// ============================================================================
// JMidiList using macOS AudioToolbox MusicPlayer
// ============================================================================

struct JMidiList::Impl {
    MusicPlayer player = nullptr;
    MusicSequence sequence = nullptr;
    bool playing = false;

    void Clear() {
        if (player) {
            MusicPlayerStop(player);
            DisposeMusicPlayer(player);
            player = nullptr;
        }
        if (sequence) {
            DisposeMusicSequence(sequence);
            sequence = nullptr;
        }
        playing = false;
    }
};

JMidiList::JMidiList() : m_impl(std::make_unique<Impl>()) {}

JMidiList::~JMidiList() {
    Stop();
}

void JMidiList::Append(const std::string& filename) {
    m_files.push_back(filename);
}

void JMidiList::StartCurrentFromZero() {
    m_impl->Clear();
    if (m_currentIndex < 0 || m_currentIndex >= (int)m_files.size()) return;

    std::string path = AssetPath("midi/" + m_files[m_currentIndex]);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(
        kCFAllocatorDefault,
        reinterpret_cast<const UInt8*>(path.c_str()),
        (CFIndex)path.size(),
        false
    );
    if (!url) return;

    if (NewMusicSequence(&m_impl->sequence) != noErr) {
        CFRelease(url);
        return;
    }
    if (MusicSequenceFileLoad(m_impl->sequence, url, kMusicSequenceFile_MIDIType, 0) != noErr) {
        CFRelease(url);
        m_impl->Clear();
        return;
    }
    CFRelease(url);

    // Compute max track length and enable infinite looping on all tracks
    UInt32 numTracks = 0;
    MusicSequenceGetTrackCount(m_impl->sequence, &numTracks);
    MusicTimeStamp maxLen = 0.0;
    for (UInt32 i = 0; i < numTracks; ++i) {
        MusicTrack trk = nullptr;
        if (MusicSequenceGetIndTrack(m_impl->sequence, i, &trk) == noErr && trk) {
            MusicTimeStamp len = 0.0;
            UInt32 sz = sizeof(len);
            if (MusicTrackGetProperty(trk, kSequenceTrackProperty_TrackLength, &len, &sz) == noErr) {
                if (len > maxLen) maxLen = len;
            }
        }
    }
    if (maxLen > 0.0) {
        for (UInt32 i = 0; i < numTracks; ++i) {
            MusicTrack trk = nullptr;
            if (MusicSequenceGetIndTrack(m_impl->sequence, i, &trk) == noErr && trk) {
                MusicTrackLoopInfo loopInfo{maxLen, 0}; // 0 = loop forever
                MusicTrackSetProperty(trk, kSequenceTrackProperty_LoopInfo, &loopInfo, sizeof(loopInfo));
            }
        }
    }

    if (NewMusicPlayer(&m_impl->player) != noErr) {
        m_impl->Clear();
        return;
    }
    MusicPlayerSetSequence(m_impl->player, m_impl->sequence);
    MusicPlayerSetTime(m_impl->player, 0.0);
    MusicPlayerPreroll(m_impl->player);
    if (!m_paused) {
        MusicPlayerStart(m_impl->player);
        m_impl->playing = true;
    }
}

void JMidiList::Play(int index) {
    if (index < 0 || index >= (int)m_files.size()) return;
    if (m_currentIndex == index) return;
    m_currentIndex = index;
    StartCurrentFromZero();
}

void JMidiList::Replay() {
    if (m_currentIndex >= 0) {
        if (m_impl->player) {
            MusicPlayerStop(m_impl->player);
            MusicPlayerSetTime(m_impl->player, 0.0);
            if (!m_paused) {
                MusicPlayerStart(m_impl->player);
                m_impl->playing = true;
            }
        } else {
            StartCurrentFromZero();
        }
    }
}

void JMidiList::Pause() {
    m_paused = true;
    if (m_impl->player && m_impl->playing) {
        MusicPlayerStop(m_impl->player);
        m_impl->playing = false;
    }
}

void JMidiList::Resume() {
    m_paused = false;
    if (m_impl->player && !m_impl->playing && m_currentIndex >= 0) {
        MusicPlayerStart(m_impl->player);
        m_impl->playing = true;
    }
}

void JMidiList::Stop() {
    m_currentIndex = -1;
    m_impl->Clear();
}
#endif
