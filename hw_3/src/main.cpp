#include "../includes/submission.h"
#include "../third_party/httplib.h"

#include <iostream>
#include <string>

namespace {
void reply_from_store(const httplib::Result& result, httplib::Response& response) {
    if (!result) {
        response.status = 503;
        response.set_content("File storage service unavailable", "text/plain");
        return;
    }

    response.status = result->status;
    response.set_content(result->body, result->get_header_value("Content-Type"));
    if (result->has_header("Location")) {
        response.set_header("Location", result->get_header_value("Location"));
    }
}
}

int main(int argc, char** argv) {
    const std::string store_url = argc > 1 ? argv[1] : "http://127.0.0.1:8081";
    httplib::Server gateway;

    gateway.Post("/submit", [&store_url](const httplib::Request& request, httplib::Response& response) {
        httplib::Client store(store_url);
        store.set_connection_timeout(2);
        store.set_read_timeout(10);
        store.set_write_timeout(10);

        const auto student = request.get_header_value("X-Student-Id");
        const auto assignment = request.get_header_value("X-Assignment-Id");
        if (!valid_submission_id(student) || !valid_submission_id(assignment)) {
            response.status = 400;
            response.set_content("Expected valid X-Student-Id and X-Assignment-Id", "text/plain");
            return;
        }
        httplib::Headers headers{{"X-Student-Id", student}, {"X-Assignment-Id", assignment}};
        reply_from_store(store.Post("/artifacts", headers, request.body, "application/octet-stream"), response);
    });

    gateway.Get(R"(/artifacts/([1-9][0-9]*))", [&store_url](const httplib::Request& request, httplib::Response& response) {
        httplib::Client store(store_url);
        store.set_connection_timeout(2);
        store.set_read_timeout(10);
        reply_from_store(store.Get(request.path), response);
    });

    if (!gateway.listen("0.0.0.0", 8080)) {
        std::cerr << "Cannot listen on port 8080\n";
        return 1;
    }
}
