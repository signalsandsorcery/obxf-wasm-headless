/*
 * Clean-room headless compatibility shim replacing minor JUCE utility types
 * referenced by OB-Xf's pure DSP headers (src/engine/, src/core/Constants.h,
 * src/parameter/ParameterList.h), so zero libs/JUCE code is compiled.
 *
 * Copyright 2026 Signals & Sorcery contributors
 * Released under the GNU General Public License v3 or later (GPL-3.0-or-later).
 *
 * Independent headless WebAssembly port not affiliated with or endorsed by
 * Surge Synth Team or Oberheim.
 */
#ifndef OBXF_WASM_COMPAT_JUCE_CORE_H
#define OBXF_WASM_COMPAT_JUCE_CORE_H

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#ifndef JUCE_LITTLE_ENDIAN
#define JUCE_LITTLE_ENDIAN 1
#endif

#ifndef DBG
#define DBG(textToWrite)                                                                           \
    do                                                                                             \
    {                                                                                              \
    } while (false)
#endif

namespace juce
{

template <typename FloatType> struct MathConstants
{
    static constexpr FloatType pi = static_cast<FloatType>(3.14159265358979323846L);
    static constexpr FloatType twoPi = static_cast<FloatType>(6.28318530717958647692L);
    static constexpr FloatType halfPi = static_cast<FloatType>(1.57079632679489661923L);
    static constexpr FloatType sqrt2 = static_cast<FloatType>(1.41421356237309504880L);
};

template <typename Type>
constexpr Type jlimit(Type lowerLimit, Type upperLimit, Type valueToConstrain) noexcept
{
    return valueToConstrain < lowerLimit
               ? lowerLimit
               : (upperLimit < valueToConstrain ? upperLimit : valueToConstrain);
}

template <typename Type> constexpr Type jmax(Type a, Type b) noexcept { return a < b ? b : a; }
template <typename Type> constexpr Type jmin(Type a, Type b) noexcept { return b < a ? b : a; }

template <typename Type>
constexpr Type jmap(Type sourceValue, Type sourceRangeMin, Type sourceRangeMax, Type targetRangeMin,
                    Type targetRangeMax) noexcept
{
    return targetRangeMin + ((targetRangeMax - targetRangeMin) * (sourceValue - sourceRangeMin)) /
                                (sourceRangeMax - sourceRangeMin);
}

template <typename FloatType> inline int roundToInt(FloatType value) noexcept
{
    return static_cast<int>(std::lround(value));
}

struct ByteOrder
{
    static constexpr uint32_t swap(uint32_t v) noexcept { return __builtin_bswap32(v); }

    static constexpr uint32_t swapIfLittleEndian(uint32_t v) noexcept
    {
        return __builtin_bswap32(v);
    }

    static inline uint32_t littleEndianInt(const void *bytes) noexcept
    {
        const auto *b = static_cast<const uint8_t *>(bytes);
        return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) |
               (static_cast<uint32_t>(b[2]) << 16) | (static_cast<uint32_t>(b[3]) << 24);
    }

    static inline uint32_t bigEndianInt(const void *bytes) noexcept
    {
        const auto *b = static_cast<const uint8_t *>(bytes);
        return (static_cast<uint32_t>(b[0]) << 24) | (static_cast<uint32_t>(b[1]) << 16) |
               (static_cast<uint32_t>(b[2]) << 8) | static_cast<uint32_t>(b[3]);
    }
};

class Random
{
  public:
    Random() noexcept
    {
        static std::atomic<int64_t> sCounter{0x13579BDF2468ACE1LL};
        setSeed(sCounter.fetch_add(0x9E3779B97F4A7C15LL, std::memory_order_relaxed));
    }

    explicit Random(int64_t seedValue) noexcept { setSeed(seedValue); }

    void setSeed(int64_t newSeed) noexcept { seed_ = newSeed; }

    int nextInt() noexcept
    {
        seed_ = static_cast<int64_t>((static_cast<uint64_t>(seed_) * 0x5DEECE66DULL + 11ULL) &
                                     0xFFFFFFFFFFFFULL);
        return static_cast<int>(seed_ >> 16);
    }

    float nextFloat() noexcept
    {
        return static_cast<uint32_t>(nextInt()) / static_cast<float>(0x100000000ULL);
    }

    static Random &getSystemRandom() noexcept
    {
        static Random sysRng(0x517CC1B727220A95LL);
        return sysRng;
    }

  private:
    int64_t seed_{1};
};

class String
{
  public:
    String() = default;
    String(const char *s) : s_(s ? s : "") {}
    String(const std::string &s) : s_(s) {}
    String(std::string &&s) noexcept : s_(std::move(s)) {}
    String(std::string_view sv) : s_(sv) {}
    explicit String(int v) : s_(std::to_string(v)) {}
    explicit String(double v) : s_(std::to_string(v)) {}

    const std::string &toStdString() const noexcept { return s_; }
    const char *toRawUTF8() const noexcept { return s_.c_str(); }
    bool isEmpty() const noexcept { return s_.empty(); }
    bool isNotEmpty() const noexcept { return !s_.empty(); }

    int compare(const String &other) const noexcept { return s_.compare(other.s_); }
    int compare(const std::string &other) const noexcept { return s_.compare(other); }
    int compare(const char *other) const noexcept { return s_.compare(other ? other : ""); }

    bool operator==(const String &o) const noexcept { return s_ == o.s_; }
    bool operator!=(const String &o) const noexcept { return s_ != o.s_; }
    bool operator<(const String &o) const noexcept { return s_ < o.s_; }
    bool operator==(const char *o) const noexcept { return s_ == (o ? o : ""); }
    bool operator!=(const char *o) const noexcept { return s_ != (o ? o : ""); }
    bool operator==(const std::string &o) const noexcept { return s_ == o; }
    bool operator!=(const std::string &o) const noexcept { return s_ != o; }

    friend bool operator==(const char *a, const String &b) noexcept { return b == a; }
    friend bool operator!=(const char *a, const String &b) noexcept { return b != a; }
    friend bool operator==(const std::string &a, const String &b) noexcept { return b == a; }
    friend bool operator!=(const std::string &a, const String &b) noexcept { return b != a; }

    friend String operator+(const String &a, const String &b) { return String(a.s_ + b.s_); }
    friend String operator+(const char *a, const String &b)
    {
        return String(std::string(a ? a : "") + b.s_);
    }
    friend String operator+(const String &a, const char *b)
    {
        return String(a.s_ + (b ? b : ""));
    }

    friend std::ostream &operator<<(std::ostream &os, const String &s) { return os << s.s_; }

  private:
    std::string s_;
};

class XmlElement
{
  public:
    explicit XmlElement(const String &tagName) : tag_(tagName) {}
    explicit XmlElement(const char *tagName) : tag_(tagName) {}

    const String &getTagName() const noexcept { return tag_; }
    bool hasTagName(const char *name) const noexcept { return tag_ == name; }

    bool hasAttribute(const String &name) const
    {
        return attrs_.find(name.toStdString()) != attrs_.end();
    }

    String getStringAttribute(const String &name, const String &defaultVal = {}) const
    {
        auto it = attrs_.find(name.toStdString());
        return it != attrs_.end() ? String(it->second) : defaultVal;
    }

    double getDoubleAttribute(const String &name, double defaultVal = 0.0) const
    {
        auto it = attrs_.find(name.toStdString());
        if (it == attrs_.end() || it->second.empty())
        {
            return defaultVal;
        }
        char *end = nullptr;
        const double val = std::strtod(it->second.c_str(), &end);
        return end != it->second.c_str() ? val : defaultVal;
    }

    int getIntAttribute(const String &name, int defaultVal = 0) const
    {
        auto it = attrs_.find(name.toStdString());
        if (it == attrs_.end() || it->second.empty())
        {
            return defaultVal;
        }
        char *end = nullptr;
        const long val = std::strtol(it->second.c_str(), &end, 10);
        return end != it->second.c_str() ? static_cast<int>(val) : defaultVal;
    }

    bool getBoolAttribute(const String &name, bool defaultVal = false) const
    {
        auto it = attrs_.find(name.toStdString());
        if (it == attrs_.end() || it->second.empty())
        {
            return defaultVal;
        }
        const auto &v = it->second;
        return v == "1" || v == "true" || v == "TRUE" || v == "yes";
    }

    void setAttribute(const String &name, const String &val)
    {
        attrs_[name.toStdString()] = val.toStdString();
    }
    void setAttribute(const String &name, int val)
    {
        attrs_[name.toStdString()] = std::to_string(val);
    }
    void setAttribute(const String &name, double val)
    {
        attrs_[name.toStdString()] = std::to_string(val);
    }

    void addChildElement(XmlElement *child)
    {
        if (child)
        {
            childPtrs_.push_back(child);
            children_.emplace_back(child);
        }
    }

    const XmlElement *getChildByName(const char *name) const
    {
        for (const auto *c : childPtrs_)
        {
            if (c->hasTagName(name))
            {
                return c;
            }
        }
        return nullptr;
    }

    const std::vector<XmlElement *> &getChildIterator() const noexcept { return childPtrs_; }

  private:
    String tag_;
    std::unordered_map<std::string, std::string> attrs_;
    std::vector<std::unique_ptr<XmlElement>> children_;
    std::vector<XmlElement *> childPtrs_;
};

namespace detail
{

inline void appendUtf8Codepoint(std::string &out, uint32_t cp)
{
    if (cp <= 0x7Fu)
    {
        out.push_back(static_cast<char>(cp));
    }
    else if (cp <= 0x7FFu)
    {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
    else if (cp <= 0xFFFFu)
    {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
    else if (cp <= 0x10FFFFu)
    {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

inline std::string unescapeXml(std::string_view sv)
{
    std::string out;
    out.reserve(sv.size());
    for (size_t i = 0; i < sv.size(); ++i)
    {
        if (sv[i] == '&')
        {
            const auto semi = sv.find(';', i + 1);
            if (semi != std::string_view::npos)
            {
                const auto ent = sv.substr(i + 1, semi - i - 1);
                if (ent == "amp")
                {
                    out.push_back('&');
                    i = semi;
                    continue;
                }
                if (ent == "lt")
                {
                    out.push_back('<');
                    i = semi;
                    continue;
                }
                if (ent == "gt")
                {
                    out.push_back('>');
                    i = semi;
                    continue;
                }
                if (ent == "quot")
                {
                    out.push_back('"');
                    i = semi;
                    continue;
                }
                if (ent == "apos")
                {
                    out.push_back('\'');
                    i = semi;
                    continue;
                }
                if (ent.size() > 1 && ent[0] == '#')
                {
                    uint32_t cp = 0;
                    if (ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X'))
                    {
                        cp = static_cast<uint32_t>(
                            std::strtoul(std::string(ent.substr(2)).c_str(), nullptr, 16));
                    }
                    else
                    {
                        cp = static_cast<uint32_t>(
                            std::strtoul(std::string(ent.substr(1)).c_str(), nullptr, 10));
                    }
                    if (cp > 0)
                    {
                        appendUtf8Codepoint(out, cp);
                    }
                    i = semi;
                    continue;
                }
            }
        }
        out.push_back(sv[i]);
    }
    return out;
}

class SimpleXmlParser
{
  public:
    explicit SimpleXmlParser(std::string_view src) : src_(src) {}

    std::unique_ptr<XmlElement> parseRoot()
    {
        skipMisc();
        return parseElement();
    }

  private:
    static bool isNameChar(char c)
    {
        const auto uc = static_cast<unsigned char>(c);
        return std::isalnum(uc) || c == '_' || c == '-' || c == ':' || c == '.';
    }

    void skipWs()
    {
        while (pos_ < src_.size() &&
               (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\r' ||
                src_[pos_] == '\n'))
        {
            ++pos_;
        }
    }

    void skipMisc()
    {
        while (pos_ < src_.size())
        {
            skipWs();
            if (pos_ + 3 <= src_.size() && src_.substr(pos_, 3) == "\xEF\xBB\xBF")
            {
                pos_ += 3;
                continue;
            }
            if (pos_ + 2 <= src_.size() && src_.substr(pos_, 2) == "<?")
            {
                const auto end = src_.find("?>", pos_ + 2);
                pos_ = (end == std::string_view::npos) ? src_.size() : end + 2;
                continue;
            }
            if (pos_ + 4 <= src_.size() && src_.substr(pos_, 4) == "<!--")
            {
                const auto end = src_.find("-->", pos_ + 4);
                pos_ = (end == std::string_view::npos) ? src_.size() : end + 3;
                continue;
            }
            if (pos_ + 2 <= src_.size() && src_.substr(pos_, 2) == "<!")
            {
                const auto end = src_.find('>', pos_ + 2);
                pos_ = (end == std::string_view::npos) ? src_.size() : end + 1;
                continue;
            }
            break;
        }
    }

    std::string_view readName()
    {
        const size_t start = pos_;
        while (pos_ < src_.size() && isNameChar(src_[pos_]))
        {
            ++pos_;
        }
        return src_.substr(start, pos_ - start);
    }

    std::unique_ptr<XmlElement> parseElement()
    {
        skipMisc();
        if (pos_ >= src_.size() || src_[pos_] != '<')
        {
            return nullptr;
        }
        ++pos_; // '<'
        const auto tag = readName();
        if (tag.empty())
        {
            return nullptr;
        }

        auto elem = std::make_unique<XmlElement>(String(tag));

        while (pos_ < src_.size())
        {
            skipWs();
            if (pos_ >= src_.size())
            {
                return nullptr;
            }
            if (src_[pos_] == '/')
            {
                if (pos_ + 1 < src_.size() && src_[pos_ + 1] == '>')
                {
                    pos_ += 2;
                    return elem;
                }
                return nullptr;
            }
            if (src_[pos_] == '>')
            {
                ++pos_;
                break;
            }

            const auto attrName = readName();
            if (attrName.empty())
            {
                return nullptr;
            }
            skipWs();
            if (pos_ >= src_.size() || src_[pos_] != '=')
            {
                return nullptr;
            }
            ++pos_;
            skipWs();
            if (pos_ >= src_.size() || (src_[pos_] != '"' && src_[pos_] != '\''))
            {
                return nullptr;
            }
            const char quote = src_[pos_++];
            const size_t valStart = pos_;
            while (pos_ < src_.size() && src_[pos_] != quote)
            {
                ++pos_;
            }
            if (pos_ >= src_.size())
            {
                return nullptr;
            }
            const auto rawVal = src_.substr(valStart, pos_ - valStart);
            ++pos_; // closing quote
            elem->setAttribute(String(attrName), String(unescapeXml(rawVal)));
        }

        // Parse child elements until closing </tag>
        while (pos_ < src_.size())
        {
            skipMisc();
            if (pos_ >= src_.size())
            {
                break;
            }
            if (src_[pos_] == '<')
            {
                if (pos_ + 1 < src_.size() && src_[pos_ + 1] == '/')
                {
                    pos_ += 2;
                    readName();
                    skipWs();
                    if (pos_ < src_.size() && src_[pos_] == '>')
                    {
                        ++pos_;
                    }
                    return elem;
                }
                auto child = parseElement();
                if (!child)
                {
                    return nullptr;
                }
                elem->addChildElement(child.release());
            }
            else
            {
                // Skip text content between tags
                const auto nextLt = src_.find('<', pos_);
                pos_ = (nextLt == std::string_view::npos) ? src_.size() : nextLt;
            }
        }
        return elem;
    }

    std::string_view src_;
    size_t pos_{0};
};

} // namespace detail

inline std::unique_ptr<XmlElement> parseXML(std::string_view xmlText)
{
    while (!xmlText.empty() && xmlText.back() == '\0')
    {
        xmlText.remove_suffix(1);
    }
    return detail::SimpleXmlParser(xmlText).parseRoot();
}

// Compatible with JUCE's AudioProcessor::getXmlFromBinary ("VC2!" + uint32_le length + UTF-8 XML),
// plus fallback to direct UTF-8 XML text.
inline std::unique_ptr<XmlElement> getXmlFromBinary(const void *data, int sizeInBytes)
{
    if (!data || sizeInBytes <= 0)
    {
        return nullptr;
    }
    const auto *bytes = static_cast<const char *>(data);
    if (sizeInBytes >= 8 && std::memcmp(bytes, "VC2!", 4) == 0)
    {
        const uint32_t strLen = ByteOrder::littleEndianInt(bytes + 4);
        const size_t avail = static_cast<size_t>(sizeInBytes - 8);
        const size_t len = std::min<size_t>(strLen, avail);
        return parseXML(std::string_view(bytes + 8, len));
    }
    return parseXML(std::string_view(bytes, static_cast<size_t>(sizeInBytes)));
}

} // namespace juce

namespace std
{
template <> struct hash<juce::String>
{
    size_t operator()(const juce::String &s) const noexcept
    {
        return std::hash<std::string>{}(s.toStdString());
    }
};
} // namespace std

#endif // OBXF_WASM_COMPAT_JUCE_CORE_H
