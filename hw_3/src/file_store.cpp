#include "../includes/artifact_store.h"
#include "../third_party/httplib.h"

#include <iostream>

namespace {
constexpr int port = 8081;

void register_routes(httplib::Server& server, ArtifactStore& store) {
    server.Post("/artifacts", [&store](const httplib::Request& request, httplib::Response& response) {
        const auto id = std::to_string(store.save(request.body));
        response.status = 201;
        response.set_header("Location", "/artifacts/" + id);
        response.set_content("{\"artifact_id\":" + id + "}", "application/json");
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
