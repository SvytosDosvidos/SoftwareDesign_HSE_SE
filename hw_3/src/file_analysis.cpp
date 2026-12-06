#include "../third_party/httplib.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>

namespace {
class ReportStore {
public:
    explicit ReportStore(const std::filesystem::path& directory) : directory_(directory) {
        std::filesystem::create_directories(directory_);
    }

    void save(const std::string& id, const std::string& report) {
        std::lock_guard lock(write_mutex_);
        const auto temporary = directory_ / (id + ".tmp");
        std::ofstream file;
        file.exceptions(std::ios::failbit | std::ios::badbit);
        file.open(temporary, std::ios::binary);
        file << report;
        file.close();
        std::filesystem::rename(temporary, directory_ / (id + ".json"));
    }

    std::optional<std::string> find(const std::string& id) const {
        const auto path = directory_ / (id + ".json");
        if (!std::filesystem::exists(path)) {
            return std::nullopt;
        }
        std::ifstream file;
        file.exceptions(std::ios::failbit | std::ios::badbit);
        file.open(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

private:
    std::filesystem::path directory_;
    std::mutex write_mutex_;
};

std::string build_report(const std::string& artifact_id, const std::string& content) {
    const std::string result = content.empty()
        ? R"("status":"failed","success":false,"details":"File is empty")"
        : R"("status":"passed","success":true,"details":"File contains data")";
    return "{\"artifact_id\":" + artifact_id + "," + result + "}";
}
}

int main(int argc, char** argv) try {
    const std::string store_url = argc > 1 ? argv[1] : "http://127.0.0.1:8081";
    ReportStore reports(argc > 2 ? argv[2] : "reports");
    httplib::Server server;

    server.Get(R"(/reports/([1-9][0-9]{0,19}))", [&reports](const httplib::Request& request, httplib::Response& response) {
        auto report = reports.find(request.matches[1].str());
        if (!report) {
            response.status = 404;
            response.set_content("Report not found", "text/plain");
            return;
        }
        response.set_content(std::move(*report), "application/json");
    });

    server.Post(R"(/analyze/([1-9][0-9]{0,19}))", [&store_url, &reports](const httplib::Request& request, httplib::Response& response) {
        const auto id = request.matches[1].str();
        httplib::Client store(store_url);
        store.set_connection_timeout(2);
        store.set_read_timeout(10);
        auto artifact = store.Get("/artifacts/" + id);

        if (!artifact) {
            response.status = 503;
            response.set_content("File storage service unavailable", "text/plain");
            return;
        }
        if (artifact->status == 404) {
            response.status = 404;
            response.set_content("Artifact not found", "text/plain");
            return;
        }
        if (artifact->status != 200) {
            response.status = 502;
            response.set_content("File storage service could not return the artifact", "text/plain");
            return;
        }

        const auto report = build_report(id, artifact->body);
        reports.save(id, report);
        response.set_header("Location", "/reports/" + id);
        response.set_content(report, "application/json");
    });

    server.set_exception_handler([](const auto&, auto& response, std::exception_ptr) {
        response.status = 500;
        response.set_content("Analysis service error", "text/plain");
    });

    if (!server.listen("0.0.0.0", 8082)) {
        std::cerr << "Cannot listen on port 8082\n";
        return 1;
    }
} catch (const std::exception& error) {
    std::cerr << "Cannot start analysis service: " << error.what() << '\n';
    return 1;
}
