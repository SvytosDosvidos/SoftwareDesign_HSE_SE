#include "../third_party/httplib.h"

#include <iostream>
#include <string>

namespace {
std::string build_report(const std::string& artifact_id, const std::string& content) {
    const std::string result = content.empty()
        ? R"("status":"failed","success":false,"details":"File is empty")"
        : R"("status":"passed","success":true,"details":"File contains data")";
    return "{\"artifact_id\":" + artifact_id + "," + result + "}";
}
}

int main(int argc, char** argv) {
    const std::string store_url = argc > 1 ? argv[1] : "http://127.0.0.1:8081";
    httplib::Server server;

    server.Post(R"(/analyze/([1-9][0-9]{0,19}))", [&store_url](const httplib::Request& request, httplib::Response& response) {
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

        response.set_content(build_report(id, artifact->body), "application/json");
    });

    if (!server.listen("0.0.0.0", 8082)) {
        std::cerr << "Cannot listen on port 8082\n";
        return 1;
    }
}
