#pragma once
#include "Analysis.h"
#include <cstdint>

namespace giro::impronta {
struct History {
    Stats week, previous;
    std::map<std::string, Stats> keys;
    struct Week { int sessions = 0, seconds = 0; Count below, above, firstRoot; };
    std::array<Week,8> trend{};
    int drills = 0;
    std::string describeWeeks() const;
};

// No song names, file paths, samples or microphone data in the archive.
class Archive {
public:
    explicit Archive(const std::string& path);
    ~Archive();
    Archive(const Archive&) = delete;
    Archive& operator=(const Archive&) = delete;
    void save(std::int64_t id, const Session& session); // start time in ms, also used for edits
    History load(std::int64_t now) const;
    void clear();
private:
    struct Impl;
    Impl* db;
};
} // namespace giro::impronta
