#include "json.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

static const Json kNullJson;

const Json& Json::operator[](const std::string& key) const {
    if (t != Object) return kNullJson;
    for (auto& kv : obj) if (kv.first == key) return kv.second;
    return kNullJson;
}
bool Json::has(const std::string& key) const {
    if (t != Object) return false;
    for (auto& kv : obj) if (kv.first == key) return true;
    return false;
}
double Json::num(const std::string& key, double def) const {
    const Json& j = (*this)[key];
    return j.t == Number ? j.n : def;
}
std::string Json::str(const std::string& key, const std::string& def) const {
    const Json& j = (*this)[key];
    return j.t == String ? j.s : def;
}
bool Json::flag(const std::string& key, bool def) const { return (*this)[key].asBool(def); }
void Json::set(const std::string& key, const Json& v) {
    if (t != Object) { t = Object; obj.clear(); }
    for (auto& kv : obj) if (kv.first == key) { kv.second = v; return; }
    obj.emplace_back(key, v);
}
const Json& Json::at(size_t i) const {
    if (t != Array || i >= arr.size()) return kNullJson;
    return arr[i];
}

class JsonParser {
public:
    const char* p; const char* end; std::string err; int line = 1;
    JsonParser(const std::string& s) : p(s.data()), end(s.data() + s.size()) {}
    void ws() {
        while (p < end) {
            if (*p == '\n') { line++; p++; }
            else if (*p == ' ' || *p == '\t' || *p == '\r') p++;
            else if (*p == '/' && p + 1 < end && p[1] == '/') { while (p < end && *p != '\n') p++; }
            else break;
        }
    }
    bool fail(const char* m) { if (err.empty()) { err = std::string(m) + " (linha " + std::to_string(line) + ")"; } return false; }
    static void utf8(std::string& o, unsigned cp) {
        if (cp < 0x80) o += char(cp);
        else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 0x3F)); }
        else { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    }
    bool str(std::string& o) {
        if (*p != '"') return fail("esperado '\"'");
        p++;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                p++; if (p >= end) return fail("escape incompleto");
                switch (*p) {
                    case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break;
                    case 'b': o += '\b'; break; case 'f': o += '\f'; break;
                    case 'u': {
                        if (end - p < 5) return fail("\\u incompleto");
                        char hex[5] = {p[1], p[2], p[3], p[4], 0};
                        utf8(o, unsigned(std::strtoul(hex, nullptr, 16)));
                        p += 4; break;
                    }
                    default: o += *p;
                }
                p++;
            } else { if (*p == '\n') line++; o += *p++; }
        }
        if (p >= end) return fail("string nao terminada");
        p++; return true;
    }
    bool value(Json& v, int depth) {
        if (depth > 64) return fail("aninhamento excessivo");
        ws();
        if (p >= end) return fail("fim inesperado");
        char c = *p;
        if (c == '{') {
            p++; v.t = Json::Object; ws();
            if (p < end && *p == '}') { p++; return true; }
            while (true) {
                ws(); std::string k; if (!str(k)) return false;
                ws(); if (p >= end || *p != ':') return fail("esperado ':'"); p++;
                Json child; if (!value(child, depth + 1)) return false;
                v.obj.emplace_back(std::move(k), std::move(child));
                ws(); if (p >= end) return fail("objeto nao terminado");
                if (*p == ',') { p++; ws(); if (p < end && *p == '}') { p++; return true; } continue; }
                if (*p == '}') { p++; return true; }
                return fail("esperado ',' ou '}'");
            }
        }
        if (c == '[') {
            p++; v.t = Json::Array; ws();
            if (p < end && *p == ']') { p++; return true; }
            while (true) {
                Json child; if (!value(child, depth + 1)) return false;
                v.arr.push_back(std::move(child));
                ws(); if (p >= end) return fail("array nao terminado");
                if (*p == ',') { p++; ws(); if (p < end && *p == ']') { p++; return true; } continue; }
                if (*p == ']') { p++; return true; }
                return fail("esperado ',' ou ']'");
            }
        }
        if (c == '"') { v.t = Json::String; return str(v.s); }
        if (c == 't' && end - p >= 4 && !std::strncmp(p, "true", 4)) { v.t = Json::Bool; v.b = true; p += 4; return true; }
        if (c == 'f' && end - p >= 5 && !std::strncmp(p, "false", 5)) { v.t = Json::Bool; v.b = false; p += 5; return true; }
        if (c == 'n' && end - p >= 4 && !std::strncmp(p, "null", 4)) { v.t = Json::Null; p += 4; return true; }
        if (c == '-' || (c >= '0' && c <= '9')) {
            char buf[64]; int k = 0;
            while (p < end && k < 63 && (std::strchr("+-.eE", *p) || (*p >= '0' && *p <= '9'))) buf[k++] = *p++;
            buf[k] = 0;
            v.t = Json::Number; v.n = std::strtod(buf, nullptr); return true;
        }
        return fail("caractere inesperado");
    }
};

bool Json::parse(const std::string& text, Json& out, std::string& err) {
    JsonParser ps(text);
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
        ps.p += 3;  // BOM UTF-8 (editores do Windows)
    out = Json();
    if (!ps.value(out, 0)) { err = ps.err; return false; }
    ps.ws();
    if (ps.p != ps.end) { err = "dados extras apos o JSON"; return false; }
    return true;
}

static void escapeStr(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break; case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break; case '\t': o += "\\t"; break; case '\r': o += "\\r"; break;
            default:
                if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
                else o += char(c);
        }
    }
    o += '"';
}

void Json::dumpTo(std::string& o, int indent, int depth) const {
    auto nl = [&](int d) { if (indent > 0) { o += '\n'; o.append(size_t(d * indent), ' '); } };
    switch (t) {
        case Null: o += "null"; break;
        case Bool: o += b ? "true" : "false"; break;
        case Number: {
            char buf[48];
            if (n == double(static_cast<long long>(n)) && n < 1e15 && n > -1e15) std::snprintf(buf, sizeof buf, "%lld", (long long)n);
            else std::snprintf(buf, sizeof buf, "%.6g", n);
            o += buf; break;
        }
        case String: escapeStr(o, s); break;
        case Array:
            o += '[';
            for (size_t i = 0; i < arr.size(); i++) { if (i) o += ','; nl(depth + 1); arr[i].dumpTo(o, indent, depth + 1); }
            if (!arr.empty()) nl(depth);
            o += ']'; break;
        case Object:
            o += '{';
            for (size_t i = 0; i < obj.size(); i++) {
                if (i) o += ',';
                nl(depth + 1); escapeStr(o, obj[i].first); o += indent > 0 ? ": " : ":";
                obj[i].second.dumpTo(o, indent, depth + 1);
            }
            if (!obj.empty()) nl(depth);
            o += '}'; break;
    }
}
std::string Json::dump(int indent) const { std::string o; dumpTo(o, indent, 0); return o; }

bool readTextFile(const std::string& path, std::string& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    out.clear();
    char buf[8192]; size_t r;
    while ((r = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, r);
    std::fclose(f);
    return true;
}

bool writeTextFileAtomic(const std::string& path, const std::string& data) {
    std::string tmp = path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = (std::fflush(f) == 0) && ok;
    std::fclose(f);
    if (!ok) { std::remove(tmp.c_str()); return false; }
    std::remove(path.c_str());
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

bool loadJsonFile(const std::string& path, Json& out, std::string& err) {
    std::string text;
    if (!readTextFile(path, text)) { err = "nao foi possivel abrir " + path; return false; }
    if (!Json::parse(text, out, err)) { err = path + ": " + err; return false; }
    return true;
}
