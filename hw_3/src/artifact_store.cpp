#include "../includes/artifact_store.h"

#include <fstream>
#include <algorithm>
#include <iterator>

namespace fs = std::filesystem;

ArtifactStore::ArtifactStore(const fs::path& directory) : directory_(directory) {
    fs::create_directories(directory_);
}

std::uint64_t ArtifactStore::save(const std::string& content, const std::optional<Submission>& submission) {
    std::lock_guard lock(mutex_);

    while (!fs::create_directory(directory_ / std::to_string(next_id_))) {
        ++next_id_;
    }
    const auto id = next_id_++;
    const auto folder = directory_ / std::to_string(id);

    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(folder / "upload.tmp", std::ios::binary);
    file.write(content.data(), content.size());
    file.close();
    if (submission) {
        file.open(folder / "submission.json");
        file << submission->json(id);
        file.close();
    }
    fs::rename(folder / "upload.tmp", folder / "content");
    return id;
}

std::optional<std::string> ArtifactStore::find(const std::string& id) const {
    if (id.empty() || id.size() > 20 || id.find_first_not_of("0123456789") != std::string::npos) {
        return std::nullopt;
    }
    const auto path = directory_ / id / "content";
    if (!fs::exists(path)) {
        return std::nullopt;
    }

    std::ifstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

nlohmann::json ArtifactStore::submissions(const std::string& assignment_id) const {
    auto result = nlohmann::json::array();
    for (const auto& entry : fs::directory_iterator(directory_)) {
        const auto receipt = entry.path() / "submission.json";
        if (!fs::is_regular_file(entry.path() / "content") || !fs::is_regular_file(receipt)) {
            continue;
        }
        std::ifstream file(receipt);
        const auto submission = nlohmann::json::parse(file);
        if (submission.at("assignment_id") == assignment_id) {
            result.push_back(submission);
        }
    }

    std::sort(result.begin(), result.end(), [](const auto& left, const auto& right) {
        return left.at("artifact_id") < right.at("artifact_id");
    });
    return result;
}
