/*
 * OB-Xf Headless WebAssembly C ABI Wrapper (WEB_INSTRUMENT_ABI_V1)
 * Derived from OB-Xf (https://github.com/surge-synthesizer/OB-Xf)
 *
 * Copyright 2013-2025 Vadim Filatov, Surge Synth Team, and contributors
 * Copyright 2026 Signals & Sorcery contributors
 *
 * Released under the GNU General Public License v3 or later (GPL-3.0-or-later).
 * See LICENSE in the repository root or https://www.gnu.org/licenses/gpl-3.0.en.html.
 *
 * Independent headless WebAssembly port not affiliated with or endorsed by
 * Surge Synth Team or Oberheim.
 */

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "SynthEngine.h"
#include "ParameterList.h"
#include "Utils.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define WASM_EXPORT EMSCRIPTEN_KEEPALIVE

// clang-format off
EM_JS(void, obxf_wasm_fill_random, (unsigned char *buf, int len), {
    const view = HEAPU8.subarray(buf, buf + len);
    const c = globalThis.crypto;
    if (c && typeof c.getRandomValues === "function") {
        try { c.getRandomValues(view); return; } catch (e) {}
    }
    for (let i = 0; i < len; i++) view[i] = (Math.random() * 256) | 0;
});
// clang-format on

extern "C" int getentropy(void *buffer, size_t length)
{
    if (length > 256)
    {
        errno = EIO;
        return -1;
    }
    obxf_wasm_fill_random(static_cast<unsigned char *>(buffer), static_cast<int>(length));
    return 0;
}
#else
#define WASM_EXPORT
#endif

namespace
{

constexpr int kBlockSize = Voice::blockSize; // 32 stereo frames (4x per 128-frame Web Audio quantum)
constexpr float kDefaultTempoBpm = 120.0f;

std::string gLastError;
std::unordered_map<std::string, std::vector<uint8_t>> gStagedAssets;

template <typename F, typename R> R guarded(R onFailure, F &&fn)
{
    try
    {
        gLastError.clear();
        return fn();
    }
    catch (const std::exception &e)
    {
        gLastError = e.what();
    }
    catch (...)
    {
        gLastError = "unknown C++ exception";
    }
    return onFailure;
}

bool isSafeRelativePath(const char *rel_path)
{
    if (!rel_path || rel_path[0] == '\0')
    {
        return false;
    }
    if (rel_path[0] == '/' || rel_path[0] == '\\')
    {
        return false;
    }
    std::string p(rel_path);
    if (p.find("..") != std::string::npos)
    {
        return false;
    }
    return true;
}

using ParamHandler = std::function<void(SynthEngine &, float)>;

// Mirrors obxf::getHandlerMap() in ParameterCoordinator.h without pulling in JUCE parameter listeners.
const std::unordered_map<std::string, ParamHandler> &getEngineHandlers()
{
    using namespace SynthParam::ID;
    static const std::unordered_map<std::string, ParamHandler> handlers = {
        {Filter2PolePush, [](SynthEngine &s, float v) { s.processFilter2PolePush(v); }},
        {Filter4PoleXpander, [](SynthEngine &s, float v) { s.processFilter4PoleXpander(v); }},
        {FilterXpanderMode, [](SynthEngine &s, float v) { s.processFilterXpanderMode(v); }},
        {EnvToPWBothOscs, [](SynthEngine &s, float v) { s.processEnvToPWBothOscs(v); }},
        {Osc2PWOffset, [](SynthEngine &s, float v) { s.processOsc2PWOffset(v); }},
        {EnvToPitchBothOscs, [](SynthEngine &s, float v) { s.processPitchBothOscs(v); }},
        {FilterEnvInvert, [](SynthEngine &s, float v) { s.processFilterEnvInvert(v); }},
        {LevelSlop, [](SynthEngine &s, float v) { s.processLevelSlop(v); }},
        {EnvToPWAmount, [](SynthEngine &s, float v) { s.processEnvToPWAmount(v); }},
        {LFO1TempoSync, [](SynthEngine &s, float v) { s.processLFO1Sync(v); }},
        {LFO2TempoSync, [](SynthEngine &s, float v) { s.processLFO2Sync(v); }},
        {VelToAmpEnv, [](SynthEngine &s, float v) { s.processVelToAmpEnv(v); }},
        {VelToFilterEnv, [](SynthEngine &s, float v) { s.processVelToFilterEnv(v); }},
        {NotePriority, [](SynthEngine &s, float v) { s.processNotePriority(v); }},
        {VoiceReassign, [](SynthEngine &s, float v) { s.processVoiceReassign(v); }},
        {VibratoRate, [](SynthEngine &s, float v) { s.processVibratoLFORate(v); }},
        {VibratoWave, [](SynthEngine &s, float v) { s.processVibratoLFOWave(v); }},
        {Filter4PoleMode, [](SynthEngine &s, float v) { s.processFilter4PoleMode(v); }},
        {EnvLegatoMode, [](SynthEngine &s, float v) { s.processEnvLegatoMode(v); }},
        {EnvToPitchAmount, [](SynthEngine &s, float v) { s.processEnvToPitchAmount(v); }},
        {EnvToPitchInvert, [](SynthEngine &s, float v) { s.processEnvToPitchInvert(v); }},
        {EnvToPWInvert, [](SynthEngine &s, float v) { s.processEnvToPWInvert(v); }},
        {Polyphony, [](SynthEngine &s, float v) { s.processPolyphony(v); }},
        {UnisonVoices, [](SynthEngine &s, float v) { s.processUnisonVoices(v); }},
        {Filter2PoleBPBlend, [](SynthEngine &s, float v) { s.processFilter2PoleBPBlend(v); }},
        {HQMode, [](SynthEngine &s, float v) { s.processHQMode(v); }},
        {BendOsc2Only, [](SynthEngine &s, float v) { s.processBendOsc2Only(v); }},
        {BendUpRange, [](SynthEngine &s, float v) { s.processBendUpRange(v); }},
        {BendDownRange, [](SynthEngine &s, float v) { s.processBendDownRange(v); }},
        {RingModVol, [](SynthEngine &s, float v) { s.processRingModVolume(v); }},
        {NoiseVol, [](SynthEngine &s, float v) { s.processNoiseVolume(v); }},
        {NoiseColor, [](SynthEngine &s, float v) { s.processNoiseColor(v); }},
        {Transpose, [](SynthEngine &s, float v) { s.processTranspose(v); }},
        {Tune, [](SynthEngine &s, float v) { s.processTune(v); }},
        {OscBrightness, [](SynthEngine &s, float v) { s.processOscBrightness(v); }},
        {FilterMode, [](SynthEngine &s, float v) { s.processFilterMode(v); }},
        {LFO1Rate, [](SynthEngine &s, float v) { s.processLFO1Rate(v); }},
        {LFO1ModAmount1, [](SynthEngine &s, float v) { s.processLFO1ModAmount1(v); }},
        {LFO1ModAmount2, [](SynthEngine &s, float v) { s.processLFO1ModAmount2(v); }},
        {LFO1Wave1, [](SynthEngine &s, float v) { s.processLFO1Wave1(v); }},
        {LFO1Wave2, [](SynthEngine &s, float v) { s.processLFO1Wave2(v); }},
        {LFO1Wave3, [](SynthEngine &s, float v) { s.processLFO1Wave3(v); }},
        {LFO1ToFilterCutoff, [](SynthEngine &s, float v) { s.processLFO1ToFilterCutoff(v); }},
        {LFO1ToOsc1Pitch, [](SynthEngine &s, float v) { s.processLFO1ToOsc1Pitch(v); }},
        {LFO1ToOsc2Pitch, [](SynthEngine &s, float v) { s.processLFO1ToOsc2Pitch(v); }},
        {LFO1ToOsc1PW, [](SynthEngine &s, float v) { s.processLFO1ToOsc1PW(v); }},
        {LFO1ToOsc2PW, [](SynthEngine &s, float v) { s.processLFO1ToOsc2PW(v); }},
        {LFO1ToVolume, [](SynthEngine &s, float v) { s.processLFO1ToVolume(v); }},
        {LFO1PW, [](SynthEngine &s, float v) { s.processLFO1PW(v); }},
        {LFO2Rate, [](SynthEngine &s, float v) { s.processLFO2Rate(v); }},
        {LFO2ModAmount1, [](SynthEngine &s, float v) { s.processLFO2ModAmount1(v); }},
        {LFO2ModAmount2, [](SynthEngine &s, float v) { s.processLFO2ModAmount2(v); }},
        {LFO2Wave1, [](SynthEngine &s, float v) { s.processLFO2Wave1(v); }},
        {LFO2Wave2, [](SynthEngine &s, float v) { s.processLFO2Wave2(v); }},
        {LFO2Wave3, [](SynthEngine &s, float v) { s.processLFO2Wave3(v); }},
        {LFO2ToFilterCutoff, [](SynthEngine &s, float v) { s.processLFO2ToFilterCutoff(v); }},
        {LFO2ToOsc1Pitch, [](SynthEngine &s, float v) { s.processLFO2ToOsc1Pitch(v); }},
        {LFO2ToOsc2Pitch, [](SynthEngine &s, float v) { s.processLFO2ToOsc2Pitch(v); }},
        {LFO2ToOsc1PW, [](SynthEngine &s, float v) { s.processLFO2ToOsc1PW(v); }},
        {LFO2ToOsc2PW, [](SynthEngine &s, float v) { s.processLFO2ToOsc2PW(v); }},
        {LFO2ToVolume, [](SynthEngine &s, float v) { s.processLFO2ToVolume(v); }},
        {LFO2PW, [](SynthEngine &s, float v) { s.processLFO2PW(v); }},
        {PortamentoSlop, [](SynthEngine &s, float v) { s.processPortamentoSlop(v); }},
        {FilterSlop, [](SynthEngine &s, float v) { s.processFilterSlop(v); }},
        {EnvelopeSlop, [](SynthEngine &s, float v) { s.processEnvelopeSlop(v); }},
        {OscCrossmod, [](SynthEngine &s, float v) { s.processCrossmod(v); }},
        {OscSync, [](SynthEngine &s, float v) { s.processOscSync(v); }},
        {Osc2Pitch, [](SynthEngine &s, float v) { s.processOsc2Pitch(v); }},
        {Osc2Keytrack, [](SynthEngine &s, float v) { s.processOsc2Keytrack(v); }},
        {Osc1Pitch, [](SynthEngine &s, float v) { s.processOsc1Pitch(v); }},
        {Portamento, [](SynthEngine &s, float v) { s.processPortamento(v); }},
        {Unison, [](SynthEngine &s, float v) { s.processUnison(v); }},
        {FilterKeyTrack, [](SynthEngine &s, float v) { s.processFilterKeyTrack(v); }},
        {Osc1Vol, [](SynthEngine &s, float v) { s.processOsc1Volume(v); }},
        {Osc2Vol, [](SynthEngine &s, float v) { s.processOsc2Volume(v); }},
        {OscPW, [](SynthEngine &s, float v) { s.processOscPW(v); }},
        {Osc1SawWave, [](SynthEngine &s, float v) { s.processOsc1Saw(v); }},
        {Osc2SawWave, [](SynthEngine &s, float v) { s.processOsc2Saw(v); }},
        {Osc1PulseWave, [](SynthEngine &s, float v) { s.processOsc1Pulse(v); }},
        {Osc2PulseWave, [](SynthEngine &s, float v) { s.processOsc2Pulse(v); }},
        {Volume, [](SynthEngine &s, float v) { s.processVolume(v); }},
        {UnisonDetune, [](SynthEngine &s, float v) { s.processUnisonDetune(v); }},
        {Osc2Detune, [](SynthEngine &s, float v) { s.processOsc2Detune(v); }},
        {FilterCutoff, [](SynthEngine &s, float v) { s.processFilterCutoff(v); }},
        {FilterResonance, [](SynthEngine &s, float v) { s.processFilterResonance(v); }},
        {FilterEnvAmount, [](SynthEngine &s, float v) { s.processFilterEnvAmount(v); }},
        {AmpEnvAttackCurve, [](SynthEngine &s, float v) { s.processAmpEnvAttackCurve(v); }},
        {AmpEnvAttack, [](SynthEngine &s, float v) { s.processAmpEnvAttack(v); }},
        {AmpEnvDecay, [](SynthEngine &s, float v) { s.processAmpEnvDecay(v); }},
        {AmpEnvSustain, [](SynthEngine &s, float v) { s.processAmpEnvSustain(v); }},
        {AmpEnvRelease, [](SynthEngine &s, float v) { s.processAmpEnvRelease(v); }},
        {FilterEnvAttackCurve, [](SynthEngine &s, float v) { s.processFilterEnvAttackCurve(v); }},
        {FilterEnvAttack, [](SynthEngine &s, float v) { s.processFilterEnvAttack(v); }},
        {FilterEnvDecay, [](SynthEngine &s, float v) { s.processFilterEnvDecay(v); }},
        {FilterEnvSustain, [](SynthEngine &s, float v) { s.processFilterEnvSustain(v); }},
        {FilterEnvRelease, [](SynthEngine &s, float v) { s.processFilterEnvRelease(v); }},
        {PanVoice1, [](SynthEngine &s, float v) { s.processPan(v, 1); }},
        {PanVoice2, [](SynthEngine &s, float v) { s.processPan(v, 2); }},
        {PanVoice3, [](SynthEngine &s, float v) { s.processPan(v, 3); }},
        {PanVoice4, [](SynthEngine &s, float v) { s.processPan(v, 4); }},
        {PanVoice5, [](SynthEngine &s, float v) { s.processPan(v, 5); }},
        {PanVoice6, [](SynthEngine &s, float v) { s.processPan(v, 6); }},
        {PanVoice7, [](SynthEngine &s, float v) { s.processPan(v, 7); }},
        {PanVoice8, [](SynthEngine &s, float v) { s.processPan(v, 8); }},
    };
    return handlers;
}

class ObxfHeadlessInstance
{
  public:
    explicit ObxfHeadlessInstance(float sr)
        : sample_rate_(sr > 0.f ? sr : 48000.f), engine_(std::make_unique<SynthEngine>())
    {
        auto *mb = engine_->getMotherboard();
        mb->globalLFO.seedRandom(11);
        mb->vibratoLFO.seedRandom(12);
        for (int i = 0; i < MAX_VOICES; ++i)
        {
            mb->voices[i].seedRandom(100 + 2 * i);
        }

        engine_->setSampleRate(sample_rate_);
        applyXmlPreset(nullptr);
    }

    void setPolyphony(int voices)
    {
        const int clamped = std::clamp(voices, 1, MAX_VOICES);
        engine_->getMotherboard()->setPolyphony(clamped);
    }

    bool loadPreset(const uint8_t *bytes, int len)
    {
        if (!bytes || len <= 0)
        {
            gLastError = "empty preset buffer";
            return false;
        }

        const uint8_t *payload = bytes;
        int payload_len = len;

        // 1. Check 60-byte VST2 FXP opaque chunk header ("CcnK" at 0, "FPCh" at 8)
        if (len >= 60 && std::memcmp(bytes, "CcnK", 4) == 0 &&
            std::memcmp(bytes + 8, "FPCh", 4) == 0)
        {
            const uint32_t chunk_sz = juce::ByteOrder::bigEndianInt(bytes + 56);
            payload = bytes + 60;
            payload_len = len - 60;
            if (chunk_sz > 0 && static_cast<int>(chunk_sz) <= payload_len)
            {
                payload_len = static_cast<int>(chunk_sz);
            }
        }
        // 2. Check 156-byte VST2 FXB opaque bank chunk header ("CcnK" at 0, "FBCh" at 8)
        else if (len >= 156 && std::memcmp(bytes, "CcnK", 4) == 0 &&
                 std::memcmp(bytes + 8, "FBCh", 4) == 0)
        {
            const uint32_t chunk_sz = juce::ByteOrder::bigEndianInt(bytes + 152);
            payload = bytes + 156;
            payload_len = len - 156;
            if (chunk_sz > 0 && static_cast<int>(chunk_sz) <= payload_len)
            {
                payload_len = static_cast<int>(chunk_sz);
            }
        }

        std::unique_ptr<juce::XmlElement> xml = juce::getXmlFromBinary(payload, payload_len);
        if (!xml)
        {
            gLastError = "failed to parse OB-Xf preset XML";
            return false;
        }

        return applyXmlPreset(xml.get());
    }

    void midiEvent(uint8_t status, uint8_t data1, uint8_t data2)
    {
        const uint8_t msg = status & 0xF0;
        const int8_t ch = static_cast<int8_t>(status & 0x0F);
        const int d1 = data1 & 0x7F;
        const int d2 = data2 & 0x7F;

        switch (msg)
        {
        case 0x80:
            engine_->processNoteOff(d1, static_cast<float>(d2) / 127.0f, ch);
            break;
        case 0x90:
            if (d2 == 0)
            {
                engine_->processNoteOff(d1, 0.0f, ch);
            }
            else
            {
                engine_->processNoteOn(d1, static_cast<float>(d2) / 127.0f, ch);
            }
            break;
        case 0xB0:
            switch (d1)
            {
            case 1:
                engine_->processModWheel(static_cast<float>(d2) / 127.0f);
                break;
            case 64:
                if (d2 >= 64)
                {
                    engine_->sustainOn();
                }
                else
                {
                    engine_->sustainOff();
                }
                break;
            case 74:
                engine_->processMPETimbre(ch, static_cast<float>(d2) / 127.0f);
                break;
            case 120:
                engine_->sustainOff();
                engine_->allSoundOff();
                break;
            case 123:
                engine_->sustainOff();
                engine_->allNotesOff();
                break;
            default:
                break;
            }
            break;
        case 0xD0:
            engine_->processMPEChannelPressure(ch, static_cast<float>(d1) / 127.0f);
            break;
        case 0xE0:
        {
            const int pb14 = (d2 << 7) | d1;
            const float norm = static_cast<float>(pb14 - 8192) / 8192.0f;
            engine_->processPitchWheel(norm);
            break;
        }
        default:
            break;
        }
    }

    void processBlock32(float *out_l, float *out_r)
    {
        engine_->setPlayHead(kDefaultTempoBpm, static_cast<float>(ppq_), first_block_);
        first_block_ = false;
        ppq_ += static_cast<double>(kBlockSize) * static_cast<double>(kDefaultTempoBpm) /
                (60.0 * static_cast<double>(sample_rate_));

        engine_->processBlock(out_l, out_r, kBlockSize);
    }

  private:
    bool applyXmlPreset(const juce::XmlElement *root)
    {
        std::unordered_map<std::string, float> values;
        values.reserve(ParameterList.size());
        for (const auto &p : ParameterList)
        {
            values[p.ID.toStdString()] = p.meta.naturalToNormalized01(p.meta.defaultVal);
        }

        const juce::XmlElement *progEl = nullptr;
        uint64_t version = currentStreamingVersion;

        if (root)
        {
            if (root->hasAttribute("ob-xf_version"))
            {
                version = fromHumanReadableVersion(
                    root->getStringAttribute("ob-xf_version").toStdString());
            }

            if (const auto *childProg = root->getChildByName("program"))
            {
                progEl = childProg;
            }
            else if (const auto *progs = root->getChildByName("programs"))
            {
                progEl = progs->getChildByName("program");
            }
            else if (root->hasTagName("OB-Xf") || root->hasTagName("program"))
            {
                progEl = root;
            }
            else
            {
                gLastError = "unrecognized root XML element in OB-Xf preset";
                return false;
            }

            if (!progEl)
            {
                gLastError = "missing program element in OB-Xf preset";
                return false;
            }

            const bool newFormat = progEl->hasAttribute("voiceCount");
            for (auto &[id, v] : values)
            {
                if (progEl->hasAttribute(id))
                {
                    v = static_cast<float>(progEl->getDoubleAttribute(id, v));
                }
                if (!newFormat && id == "POLYPHONY")
                {
                    v *= 0.25f;
                }
                if (version < 0x2025'12'13 && id == SynthParam::ID::UnisonVoices)
                {
                    const int old = std::clamp(
                        static_cast<int>(std::round(v * (MAX_PANNINGS - 1))), 0, MAX_PANNINGS - 1);
                    v = static_cast<float>(old) / static_cast<float>(MAX_VOICES - 1);
                }
            }
        }

        engine_->sustainOff();
        engine_->allSoundOff();

        const auto &handlers = getEngineHandlers();
        for (const auto &p : ParameterList)
        {
            const auto id = p.ID.toStdString();
            if (auto h = handlers.find(id); h != handlers.end())
            {
                h->second(*engine_, values[id]);
            }
        }

        auto *mb = engine_->getMotherboard();
        mb->voiceMatrix.fromElement(progEl ? progEl->getChildByName("VoiceMatrix") : nullptr);
        mb->recalculateAllMatrices();
        return true;
    }

    float sample_rate_ = 48000.f;
    double ppq_ = 0.0;
    bool first_block_ = true;
    std::unique_ptr<SynthEngine> engine_;
};

} // namespace

extern "C"
{

    WASM_EXPORT int wasm_synth_get_block_size() { return kBlockSize; }

    WASM_EXPORT void *wasm_synth_create(float sample_rate)
    {
        if (sample_rate <= 0.f)
        {
            sample_rate = 48000.f;
        }
        return guarded(static_cast<void *>(nullptr), [sample_rate]() -> void * {
            auto inst = std::make_unique<ObxfHeadlessInstance>(sample_rate);
            return static_cast<void *>(inst.release());
        });
    }

    WASM_EXPORT void wasm_synth_destroy(void *handle)
    {
        if (!handle)
        {
            return;
        }
        auto *inst = static_cast<ObxfHeadlessInstance *>(handle);
        delete inst;
    }

    WASM_EXPORT bool wasm_synth_stage_asset(const char *rel_path, const uint8_t *bytes, int len)
    {
        if (!isSafeRelativePath(rel_path) || !bytes || len < 0)
        {
            return false;
        }
        return guarded(false, [=]() {
            gStagedAssets[std::string(rel_path)] = std::vector<uint8_t>(bytes, bytes + len);
            return true;
        });
    }

    WASM_EXPORT void wasm_synth_refresh_assets(void *handle) { (void)handle; }

    WASM_EXPORT void wasm_synth_set_polyphony(void *handle, int polyphony_limit)
    {
        if (!handle || polyphony_limit < 1)
        {
            return;
        }
        auto *inst = static_cast<ObxfHeadlessInstance *>(handle);
        inst->setPolyphony(polyphony_limit);
    }

    WASM_EXPORT bool wasm_synth_load_preset(void *handle, const uint8_t *bytes, int len)
    {
        if (!handle || !bytes || len <= 0)
        {
            return false;
        }
        auto *inst = static_cast<ObxfHeadlessInstance *>(handle);
        return guarded(false, [=]() { return inst->loadPreset(bytes, len); });
    }

    WASM_EXPORT void wasm_synth_midi_event(void *handle, uint8_t status, uint8_t data1,
                                           uint8_t data2)
    {
        if (!handle)
        {
            return;
        }
        auto *inst = static_cast<ObxfHeadlessInstance *>(handle);
        inst->midiEvent(status, data1, data2);
    }

    WASM_EXPORT void wasm_synth_process_32(void *handle, float *out_l, float *out_r)
    {
        if (!handle || !out_l || !out_r)
        {
            return;
        }
        auto *inst = static_cast<ObxfHeadlessInstance *>(handle);
        inst->processBlock32(out_l, out_r);
    }

    WASM_EXPORT const char *wasm_synth_last_error() { return gLastError.c_str(); }

    WASM_EXPORT const char *wasm_synth_source_info()
    {
#ifndef OBXF_WASM_SOURCE_COMMIT
#define OBXF_WASM_SOURCE_COMMIT "unknown"
#endif
#ifndef OBXF_WASM_SOURCE_URL
#define OBXF_WASM_SOURCE_URL "https://github.com/signalsandsorcery/obxf-wasm-headless"
#endif
        return "GPL-3.0-or-later " OBXF_WASM_SOURCE_URL " " OBXF_WASM_SOURCE_COMMIT;
    }

} // extern "C"
