/*
 * Headless compatibility header for OB-Xf WebAssembly builds (GPL-3.0-or-later).
 */
#ifndef OBXF_WASM_COMPAT_JUCE_DSP_H
#define OBXF_WASM_COMPAT_JUCE_DSP_H

#include <cmath>
#include <juce_core/juce_core.h>

namespace juce::dsp::FastMathApproximations
{
template <typename FloatType> inline FloatType sin(FloatType x) noexcept { return std::sin(x); }
} // namespace juce::dsp::FastMathApproximations

#endif // OBXF_WASM_COMPAT_JUCE_DSP_H
