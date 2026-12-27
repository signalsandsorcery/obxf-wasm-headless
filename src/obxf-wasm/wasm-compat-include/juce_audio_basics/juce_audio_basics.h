/*
 * Headless compatibility header for OB-Xf WebAssembly builds (GPL-3.0-or-later).
 * Stubs unused JUCE AudioParameter wrapper declarations at the bottom of SynthParam.h
 * so SynthParam.h compiles untouched with zero libs/JUCE code.
 */
#ifndef OBXF_WASM_COMPAT_JUCE_AUDIO_BASICS_H
#define OBXF_WASM_COMPAT_JUCE_AUDIO_BASICS_H

#include <functional>
#include <juce_core/juce_core.h>

namespace juce
{

struct ParameterID
{
    String id;
    int versionHint{1};
    ParameterID() = default;
    ParameterID(const String &s, int v = 1) : id(s), versionHint(v) {}
};

template <typename ValueType> struct NormalisableRange
{
    ValueType start{0};
    ValueType end{1};
    NormalisableRange() = default;
    NormalisableRange(ValueType s, ValueType e) : start(s), end(e) {}
};

struct AudioProcessorParameter
{
    enum Category
    {
        genericParameter = 0
    };
    virtual ~AudioProcessorParameter() = default;
    virtual float getValue() const { return 0.f; }
};

struct RangedAudioParameter : AudioProcessorParameter
{
};

struct AudioParameterFloatAttributes
{
    AudioParameterFloatAttributes withLabel(const String &) const { return *this; }
    AudioParameterFloatAttributes withCategory(AudioProcessorParameter::Category) const
    {
        return *this;
    }
    AudioParameterFloatAttributes
    withStringFromValueFunction(std::function<String(float, int)>) const
    {
        return *this;
    }
    AudioParameterFloatAttributes withValueFromStringFunction(std::function<float(const String &)>)
        const
    {
        return *this;
    }
};

struct AudioParameterFloat : RangedAudioParameter
{
    AudioParameterFloat(const ParameterID &, const String &, NormalisableRange<float>, float,
                        const AudioParameterFloatAttributes & = {})
    {
    }
};

} // namespace juce

#endif // OBXF_WASM_COMPAT_JUCE_AUDIO_BASICS_H
