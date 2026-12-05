#pragma once

#include <cstdint>
#include <string>
#include <string_view>

inline bool valid_submission_id(std::string_view id) {
    constexpr auto allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-";
    return !id.empty() && id.size() <= 64 && id.find_first_not_of(allowed) == id.npos;
}

struct Submission {
    std::string student_id;
    std::string assignment_id;
    std::int64_t submitted_at;

    std::string json(std::uint64_t artifact_id) const {
        return "{\"artifact_id\":" + std::to_string(artifact_id) +
               ",\"student_id\":\"" + student_id +
               "\",\"assignment_id\":\"" + assignment_id +
               "\",\"submitted_at\":" + std::to_string(submitted_at) + "}";
    }
};
