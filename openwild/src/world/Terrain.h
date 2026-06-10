#pragma once
// Seamless world terrain. The overworld is a single heightmapped grid
// streamed in chunks (chunk = 32x32 cells); biome + height per cell.
// Loaded from assets/maps/*.map — an ASCII grid so the sample map is
// hand-editable — with heights derived per biome + smooth noise.

#include <fstream>
#include <string>
#include <vector>

#include "../core/Math.h"

namespace ow {

enum class Biome : char {
    Plains = '.', Forest = 'f', Mountain = 'M', Snow = 'S',
    Desert = 'd', Water = 'w', Village = 'v', Ruins = 'r', Swamp = 's',
};

inline const char* biomeName(Biome b) {
    switch (b) {
        case Biome::Plains: return "Plains";
        case Biome::Forest: return "Forest";
        case Biome::Mountain: return "Mountain";
        case Biome::Snow: return "Snowfield";
        case Biome::Desert: return "Desert";
        case Biome::Water: return "Lake";
        case Biome::Village: return "Village";
        case Biome::Ruins: return "Ruins";
        case Biome::Swamp: return "Swamp";
    }
    return "?";
}

class Terrain {
public:
    static constexpr float kCellSize = 10.f;  // world metres per map cell
    static constexpr int kChunkCells = 32;

    bool loadFromFile(const std::string& path) {
        std::ifstream in(path);
        if (!in) return false;
        grid_.clear();
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            grid_.push_back(line);
        }
        if (grid_.empty()) return false;
        width_ = static_cast<int>(grid_[0].size());
        height_ = static_cast<int>(grid_.size());
        for (auto& row : grid_) row.resize(static_cast<size_t>(width_), '.');
        return true;
    }

    // Tiny built-in map so the engine still boots without assets.
    void loadFallback() {
        grid_ = {
            "....ffff....MMMM",
            "....ffff....MMMM",
            "vv..ffff..rrMMSS",
            "vv........rr..SS",
            "....wwww........",
            "....wwww....dddd",
            "................",
        };
        width_ = static_cast<int>(grid_[0].size());
        height_ = static_cast<int>(grid_.size());
    }

    Biome biomeAt(const Vec3& pos) const {
        int cx = static_cast<int>(pos.x / kCellSize);
        int cz = static_cast<int>(pos.z / kCellSize);
        if (cx < 0 || cz < 0 || cx >= width_ || cz >= height_) return Biome::Plains;
        return static_cast<Biome>(grid_[static_cast<size_t>(cz)][static_cast<size_t>(cx)]);
    }

    // Ground height: biome base + deterministic ripple, so climbing and
    // gliding have real slopes to work with.
    float groundHeight(const Vec3& pos) const {
        Biome b = biomeAt(pos);
        float base = 0.f;
        switch (b) {
            case Biome::Mountain: base = 60.f; break;
            case Biome::Snow: base = 80.f; break;
            case Biome::Ruins: base = 8.f; break;
            case Biome::Forest: base = 4.f; break;
            case Biome::Water: return -2.f;
            default: base = 0.f; break;
        }
        float ripple = std::sin(pos.x * 0.05f) * std::cos(pos.z * 0.04f) * 3.f;
        return base + ripple;
    }

    bool isWater(const Vec3& pos) const { return biomeAt(pos) == Biome::Water; }
    bool isClimbable(const Vec3& pos) const {
        Biome b = biomeAt(pos);
        return b == Biome::Mountain || b == Biome::Snow || b == Biome::Ruins;
    }
    // Tall grass etc. is flammable; fire spreads across these cells.
    bool isFlammable(const Vec3& pos) const {
        Biome b = biomeAt(pos);
        return b == Biome::Plains || b == Biome::Forest;
    }

    int widthCells() const { return width_; }
    int heightCells() const { return height_; }
    float worldWidth() const { return width_ * kCellSize; }
    float worldHeight() const { return height_ * kCellSize; }

    // Which chunk a position falls in — WorldManager streams entities by chunk.
    std::pair<int, int> chunkOf(const Vec3& pos) const {
        return {static_cast<int>(pos.x / (kCellSize * kChunkCells)),
                static_cast<int>(pos.z / (kCellSize * kChunkCells))};
    }

private:
    std::vector<std::string> grid_;
    int width_ = 0, height_ = 0;
};

} // namespace ow
