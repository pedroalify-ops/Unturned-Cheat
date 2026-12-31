#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace rdr::obf {

consteval uint64_t SplitMix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

consteval uint64_t HashTimeSeed(const char* timeStr, uint64_t line, uint64_t counter) {
    uint64_t h = 0xCBF29CE484222325ull ^ (line * 0x100000001B3ull) ^ (counter * 0x9E3779B97F4A7C15ull);
    for (size_t i = 0; timeStr[i] != '\0'; ++i) {
        h ^= static_cast<uint8_t>(timeStr[i]);
        h *= 0x100000001B3ull;
    }
    return SplitMix64(h);
}

template <typename CharT>
constexpr uint64_t KeyStream(uint64_t seed, size_t index) {
    uint64_t x = seed ^ (static_cast<uint64_t>(index) * 0x9E3779B97F4A7C15ull + 0x517CC1B727220A95ull);
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

template <typename CharT, size_t N, uint64_t Seed>
struct EncryptedString {
    std::array<uint32_t, N> data{};

    consteval EncryptedString(const CharT (&str)[N]) {
        for (size_t i = 0; i < N; ++i) {
            const uint64_t k = KeyStream<CharT>(Seed, i);
            const uint32_t mask = static_cast<uint32_t>(k);
            const uint32_t rot = static_cast<uint32_t>(str[i]) ^ mask;
            data[i] = rot + static_cast<uint32_t>((k >> 32) & 0xFFFFu);
        }
    }

    void DecryptTo(CharT* out) const {

        volatile uint64_t runtimeSeed = Seed;
        const uint64_t s = runtimeSeed;
        for (size_t i = 0; i < N; ++i) {
            const uint64_t k = KeyStream<CharT>(s, i);
            const uint32_t sub = data[i] - static_cast<uint32_t>((k >> 32) & 0xFFFFu);
            out[i] = static_cast<CharT>(sub ^ static_cast<uint32_t>(k));
        }
    }

    std::basic_string<CharT> Str() const {
        std::basic_string<CharT> out(N - 1, CharT{0});
        std::array<CharT, N> tmp{};
        DecryptTo(tmp.data());
        for (size_t i = 0; i + 1 < N; ++i) out[i] = tmp[i];
        Wipe(tmp.data(), N);
        return out;
    }

    static void Wipe(CharT* buf, size_t count) {
        volatile CharT* p = buf;
        for (size_t i = 0; i < count; ++i) p[i] = CharT{0};
    }
};

template <typename CharT, size_t N>
struct TempDecrypted {
    CharT buf[N]{};

    template <uint64_t Seed>
    explicit TempDecrypted(const EncryptedString<CharT, N, Seed>& enc) {
        enc.DecryptTo(buf);
    }

    ~TempDecrypted() {
        volatile CharT* p = buf;
        for (size_t i = 0; i < N; ++i) p[i] = CharT{0};
    }

    TempDecrypted(const TempDecrypted&) = delete;
    TempDecrypted& operator=(const TempDecrypted&) = delete;

    const CharT* Get() const { return buf; }
    operator const CharT*() const { return buf; }
};

template <typename CharT, size_t N, uint64_t Seed>
auto MakeTemp(const EncryptedString<CharT, N, Seed>& enc) {
    return TempDecrypted<CharT, N>(enc);
}

}

#define RDR_OBF_SEED() ::rdr::obf::HashTimeSeed(__TIME__, static_cast<uint64_t>(__LINE__), static_cast<uint64_t>(__COUNTER__))

#define RDR_ENC(str) \
    ([]() consteval { \
        using CharT = std::remove_cv_t<std::remove_reference_t<decltype(str[0])>>; \
        constexpr size_t N = sizeof(str) / sizeof(str[0]); \
        return ::rdr::obf::EncryptedString<CharT, N, RDR_OBF_SEED()>(str); \
    }())

#define RDR_CSTR(str) (::rdr::obf::MakeTemp(RDR_ENC(str)).Get())

#define RDR_STR(str) (RDR_ENC(str).Str())
