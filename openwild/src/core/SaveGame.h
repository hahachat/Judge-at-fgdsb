#pragma once
// Save/load. Human-readable line-based format ("section.key value") so
// saves are diffable and debuggable; swap the backend for binary or
// platform save-data APIs when porting. Saves capture: player vitals &
// position, stamina, clock, weather, inventory (with durability),
// upgrades, quest progress, shrine/location discovery, and the RNG seed
// for reproducible procedural events.

#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace ow {

class SaveFile {
public:
    void set(const std::string& key, const std::string& value) { data_[key] = value; }
    void setf(const std::string& key, float v) { data_[key] = std::to_string(v); }
    void seti(const std::string& key, int v) { data_[key] = std::to_string(v); }

    // Repeated records (inventory rows, quest rows) live in ordered lists.
    void pushRow(const std::string& section, const std::string& row) {
        rows_[section].push_back(row);
    }

    std::string get(const std::string& key, const std::string& fallback = "") const {
        auto it = data_.find(key);
        return it == data_.end() ? fallback : it->second;
    }
    float getf(const std::string& key, float fallback = 0.f) const {
        auto it = data_.find(key);
        return it == data_.end() ? fallback : std::stof(it->second);
    }
    int geti(const std::string& key, int fallback = 0) const {
        auto it = data_.find(key);
        return it == data_.end() ? fallback : std::stoi(it->second);
    }
    const std::vector<std::string>& rows(const std::string& section) const {
        static const std::vector<std::string> kEmpty;
        auto it = rows_.find(section);
        return it == rows_.end() ? kEmpty : it->second;
    }

    bool writeTo(const std::string& path) const {
        std::ofstream out(path);
        if (!out) return false;
        out << "# OpenWild save v1\n";
        for (auto& [k, v] : data_) out << k << " = " << v << "\n";
        for (auto& [section, rows] : rows_)
            for (auto& r : rows) out << "@" << section << " " << r << "\n";
        return true;
    }

    bool readFrom(const std::string& path) {
        std::ifstream in(path);
        if (!in) return false;
        data_.clear();
        rows_.clear();
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            if (line[0] == '@') {
                size_t sp = line.find(' ');
                if (sp == std::string::npos) continue;
                rows_[line.substr(1, sp - 1)].push_back(line.substr(sp + 1));
            } else {
                size_t eq = line.find(" = ");
                if (eq == std::string::npos) continue;
                data_[line.substr(0, eq)] = line.substr(eq + 3);
            }
        }
        return true;
    }

private:
    std::unordered_map<std::string, std::string> data_;
    std::unordered_map<std::string, std::vector<std::string>> rows_;
};

} // namespace ow
