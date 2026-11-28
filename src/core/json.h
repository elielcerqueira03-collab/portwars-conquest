// PortWars: Conquest - JSON minimo (leitura e escrita) para dados e salvamento
#pragma once
#include <string>
#include <utility>
#include <vector>

class Json {
public:
    enum Type { Null, Bool, Number, String, Array, Object };
    Json() = default;
    static Json number(double v) { Json j; j.t = Number; j.n = v; return j; }
    static Json boolean(bool v) { Json j; j.t = Bool; j.b = v; return j; }
    static Json string(const std::string& v) { Json j; j.t = String; j.s = v; return j; }
    static Json array() { Json j; j.t = Array; return j; }
    static Json object() { Json j; j.t = Object; return j; }

    Type type() const { return t; }
    bool isNull() const { return t == Null; }
    bool isObject() const { return t == Object; }
    bool isArray() const { return t == Array; }
    bool isNumber() const { return t == Number; }
    bool isString() const { return t == String; }

    double asNumber(double def = 0) const { return t == Number ? n : def; }
    bool asBool(bool def = false) const { return t == Bool ? b : (t == Number ? n != 0 : def); }
    const std::string& asString() const { return s; }

    // Acesso a objeto
    const Json& operator[](const std::string& key) const;
    bool has(const std::string& key) const;
    double num(const std::string& key, double def = 0) const;
    std::string str(const std::string& key, const std::string& def = "") const;
    bool flag(const std::string& key, bool def = false) const;
    void set(const std::string& key, const Json& v);
    const std::vector<std::pair<std::string, Json>>& items() const { return obj; }

    // Acesso a array
    size_t size() const { return t == Array ? arr.size() : (t == Object ? obj.size() : 0); }
    const Json& at(size_t i) const;
    void push(const Json& v) { if (t != Array) { t = Array; } arr.push_back(v); }
    const std::vector<Json>& elements() const { return arr; }

    static bool parse(const std::string& text, Json& out, std::string& err);
    std::string dump(int indent = 2) const;

private:
    Type t = Null;
    double n = 0;
    bool b = false;
    std::string s;
    std::vector<Json> arr;
    std::vector<std::pair<std::string, Json>> obj;
    void dumpTo(std::string& out, int indent, int depth) const;
    friend class JsonParser;
};

bool readTextFile(const std::string& path, std::string& out);
bool writeTextFileAtomic(const std::string& path, const std::string& data);
bool loadJsonFile(const std::string& path, Json& out, std::string& err);
