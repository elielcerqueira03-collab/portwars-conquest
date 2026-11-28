#include "loc.h"

#include "json.h"
#include "log.h"
#include "paths.h"

Loc gLoc;

static void fill(const Json& j, std::unordered_map<std::string, std::string>& m) {
    for (auto& kv : j.items()) if (kv.second.isString()) m[kv.first] = kv.second.asString();
}

bool Loc::load(const std::string& dataDir, const std::string& lang) {
    map_.clear(); fallback_.clear();
    lang_ = lang;
    std::string err;
    Json pt;
    if (loadJsonFile(joinPath(dataDir, "data/localization/pt_BR.json"), pt, err)) fill(pt, fallback_);
    else logWarn("idioma: %s", err.c_str());
    if (lang == "pt_BR") { map_ = fallback_; return true; }
    Json j;
    if (!loadJsonFile(joinPath(dataDir, "data/localization/" + lang + ".json"), j, err)) {
        logWarn("idioma: %s", err.c_str());
        map_ = fallback_;
        return false;
    }
    fill(j, map_);
    return true;
}

const std::string& Loc::get(const std::string& key) const {
    auto it = map_.find(key);
    if (it != map_.end()) return it->second;
    auto f = fallback_.find(key);
    if (f != fallback_.end()) return f->second;
    static thread_local std::string miss;
    miss = key;
    return miss;
}
