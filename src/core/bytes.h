// PortWars: Conquest - serializacao binaria com verificacao de limites
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct ByteWriter {
    std::vector<uint8_t> buf;
    void u8(uint8_t v) { buf.push_back(v); }
    void i8(int8_t v) { buf.push_back(uint8_t(v)); }
    void u16(uint16_t v) { buf.push_back(uint8_t(v)); buf.push_back(uint8_t(v >> 8)); }
    void i16(int16_t v) { u16(uint16_t(v)); }
    void u32(uint32_t v) { for (int i = 0; i < 4; i++) buf.push_back(uint8_t(v >> (8 * i))); }
    void f32(float f) { uint32_t v; std::memcpy(&v, &f, 4); u32(v); }
    void str(const std::string& s) {
        size_t n = s.size() > 255 ? 255 : s.size();
        u8(uint8_t(n));
        buf.insert(buf.end(), s.begin(), s.begin() + n);
    }
    size_t size() const { return buf.size(); }
};

struct ByteReader {
    const uint8_t* p;
    size_t n, i = 0;
    bool ok = true;
    ByteReader(const uint8_t* data, size_t len) : p(data), n(len) {}
    bool need(size_t k) { if (!ok || i + k > n) { ok = false; return false; } return true; }
    uint8_t u8() { if (!need(1)) return 0; return p[i++]; }
    int8_t i8() { return int8_t(u8()); }
    uint16_t u16() { if (!need(2)) return 0; uint16_t v = uint16_t(p[i] | (p[i + 1] << 8)); i += 2; return v; }
    int16_t i16() { return int16_t(u16()); }
    uint32_t u32() {
        if (!need(4)) return 0;
        uint32_t v = uint32_t(p[i]) | (uint32_t(p[i + 1]) << 8) | (uint32_t(p[i + 2]) << 16) | (uint32_t(p[i + 3]) << 24);
        i += 4; return v;
    }
    float f32() { uint32_t v = u32(); float f; std::memcpy(&f, &v, 4); return f; }
    std::string str(size_t maxLen = 255) {
        size_t len = u8();
        if (len > maxLen || !need(len)) { ok = false; return {}; }
        std::string s(reinterpret_cast<const char*>(p + i), len);
        i += len; return s;
    }
    bool atEnd() const { return i == n; }
};
