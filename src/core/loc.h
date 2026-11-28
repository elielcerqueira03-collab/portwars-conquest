// PortWars: Conquest - textos externalizados (pt_BR padrao, en)
#pragma once
#include <string>
#include <unordered_map>

class Loc {
public:
    bool load(const std::string& dataDir, const std::string& lang);
    const std::string& get(const std::string& key) const;
    bool has(const std::string& key) const { return map_.count(key) || fallback_.count(key); }
    const std::string& lang() const { return lang_; }
private:
    std::unordered_map<std::string, std::string> map_, fallback_;
    std::string lang_;
};

extern Loc gLoc;
inline const char* T(const char* key) { return gLoc.get(key).c_str(); }
