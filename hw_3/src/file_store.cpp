#include "../includes/artifact_store.h"
#include "../third_party/httplib.h"

#include <chrono>
#include <iostream>

namespace {
constexpr int port = 8081;

void register_routes(httplib::Server& server, ArtifactStore& store) {
    server.Post("/artifacts", [&store](const httplib::Request& request, httplib::Response& response) {
        std::optional<Submission> submission;
        if (request.has_header("X-Student-Id") || request.has_header("X-Assignment-Id")) {
            const auto student = request.get_header_value("X-Student-Id");
            const auto assignment = request.get_header_value("X-Assignment-Id");
            if (!valid_submission_id(student) || !valid_submission_id(assignment)) {
                response.status = 400;
                response.set_content("Expected valid X-Student-Id and X-Assignment-Id", "text/plain");
                return;
            }
            const auto now = std::chrono::system_clock::now();
            submission = Submission{student, assignment, std::chrono::floor<std::chrono::seconds>(now).time_since_epoch().count()};
        }
        const auto id = store.save(request.body, submission);
        response.status = 201;
        response.set_header("Location", "/artifacts/" + std::to_string(id));
        const auto receipt = submission ? submission->json(id) : "{\"artifact_id\":" + std::to_string(id) + "}";
        response.set_content(receipt, "application/json");
    });

    server.Get(R"(/assignments/([A-Za-z0-9_-]{1,64})/submissions)", [&store](const httplib::Request& request, httplib::Response& response) {
        response.set_content(store.submissions(request.matches[1].str()).dump(), "application/json");
    });

    server.Get(R"(/artifacts/([1-9][0-9]*))", [&store](const httplib::Request& request, httplib::Response& response) {
        const auto id = request.matches[1].str();
        auto content = store.find(id);
        if (!content) {
            response.status = 404;
            response.set_content("Artifact not found", "text/plain");
            return;
        }
        response.set_content(std::move(*content), "application/octet-stream");
    });

    server.set_exception_handler([](const auto&, auto& response, std::exception_ptr) {
        response.status = 500;
        response.set_content("Artifact storage error", "text/plain");
    });
}
}

int main(int argc, char** argv) {
    const char* storage_directory = argc > 1 ? argv[1] : "artifacts";
    try {
        ArtifactStore store(storage_directory);
        httplib::Server server;
        register_routes(server, store);
        if (!server.listen("0.0.0.0", port)) {
            std::cerr << "Cannot listen on port " << port << '\n';
            return 1;
        }
    } catch (const std::exception& error) {
        std::cerr << "Cannot start file store: " << error.what() << '\n';
        return 1;
    }
}
