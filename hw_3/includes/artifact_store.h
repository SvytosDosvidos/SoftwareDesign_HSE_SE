#pragma once

#include "submission.h"

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>

class ArtifactStore {
public:
    explicit ArtifactStore(const std::filesystem::path& directory);

    std::uint64_t save(const std::string& content, const std::optional<Submission>& submission);
    std::optional<std::string> find(const std::string& id) const;

private:
    std::filesystem::path directory_;
    std::uint64_t next_id_ = 1;
    std::mutex mutex_;
};
