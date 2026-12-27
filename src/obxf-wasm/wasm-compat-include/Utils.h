/*
 * Minimal headless Utils.h shim for OB-Xf WebAssembly builds (GPL-3.0-or-later).
 * Provides getPitch() and fromHumanReadableVersion() for src/engine/AudioUtils.h
 * without pulling in desktop JUCE file/theme utilities.
 */
#ifndef OBXF_SRC_UTILS_H
#define OBXF_SRC_UTILS_H

#include <cmath>
#include <exception>
#include <string>

#include "Constants.h"
#include "ParamScales.h"

inline static float getPitch(float index) { return 440.f * std::exp(mult * index); }

inline uint64_t fromHumanReadableVersion(const std::string &v)
{
    if (v.size() != 10 || v[4] != '-' || v[7] != '-')
    {
        return 0;
    }

    try
    {
        return (std::stoul(v.substr(0, 4), nullptr, 16) << 16) |
               (std::stoul(v.substr(5, 2), nullptr, 16) << 8) |
               std::stoul(v.substr(8, 2), nullptr, 16);
    }
    catch (const std::exception &)
    {
        return 0;
    }
}

#endif // OBXF_SRC_UTILS_H
