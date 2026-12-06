#include "../includes/submission.h"
#include "reports_page.h"
#include "../third_party/httplib.h"
#include "../third_party/json.hpp"

#include <iostream>
#include <string>

namespace {
using Json = nlohmann::json;

httplib::Client service_client(const std::string& url) {
    httplib::Client client(url);
    client.set_connection_timeout(2);
    client.set_read_timeout(10);
    client.set_write_timeout(10);
    return client;
}

void forward_response(const httplib::Result& result, httplib::Response& response, const char* service) {
    if (!result) {
        response.status = 503;
        response.set_content(std::string(service) + " unavailable", "text/plain");
        return;
    }
    response.status = result->status;
    response.set_content(result->body, result->get_header_value("Content-Type"));
    if (result->has_header("Location")) {
        response.set_header("Location", result->get_header_value("Location"));
    }
}

void submit(const httplib::Request& request, httplib::Response& response,
            const std::string& store_url, const std::string& analysis_url) {
    const auto student = request.get_header_value("X-Student-Id");
    const auto assignment = request.get_header_value("X-Assignment-Id");
    if (!valid_submission_id(student) || !valid_submission_id(assignment)) {
        response.status = 400;
        response.set_content("Expected valid X-Student-Id and X-Assignment-Id", "text/plain");
        return;
    }

    auto store = service_client(store_url);
    httplib::Headers headers{{"X-Student-Id", student}, {"X-Assignment-Id", assignment}};
    auto saved = store.Post("/artifacts", headers, request.body, "application/octet-stream");
    if (!saved || saved->status != 201) {
        forward_response(saved, response, "File storage service");
        return;
    }

    auto receipt = Json::parse(saved->body);
    const auto id = std::to_string(receipt.at("artifact_id").get<std::uint64_t>());
    auto analysis = service_client(analysis_url);
    auto report = analysis.Post("/analyze/" + id);
    if (!report || report->status != 200) {
        response.status = report ? report->status : 503;
        receipt["error"] = report ? report->body : "Analysis service unavailable";
        receipt["retry_path"] = "/analyze/" + id;
    } else {
        receipt["report"] = Json::parse(report->body);
        response.status = 201;
    }
    response.set_header("Location", "/artifacts/" + id);
    response.set_content(receipt.dump(), "application/json");
}

void assignment_reports(const std::string& assignment, httplib::Response& response,
                        const std::string& store_url, const std::string& analysis_url) {
    auto store = service_client(store_url);
    auto submissions = store.Get("/assignments/" + assignment + "/submissions");
    if (!submissions || submissions->status != 200) {
        forward_response(submissions, response, "File storage service");
        return;
    }

    auto rows = Json::parse(submissions->body);
    auto analysis = service_client(analysis_url);
    analysis.set_keep_alive(true);
    for (auto& row : rows) {
        const auto id = std::to_string(row.at("artifact_id").get<std::uint64_t>());
        auto report = analysis.Get("/reports/" + id);
        if (report && report->status == 404) {
            row["report"] = nullptr;
        } else if (report && report->status == 200) {
            row["report"] = Json::parse(report->body);
        } else {
            forward_response(report, response, "Analysis service");
            return;
        }
    }
    response.set_content(rows.dump(), "application/json");
}
}

int main(int argc, char** argv) {
    const std::string store_url = argc > 1 ? argv[1] : "http://127.0.0.1:8081";
    const std::string analysis_url = argc > 2 ? argv[2] : "http://127.0.0.1:8082";
    httplib::Server gateway;

    gateway.Get("/", [](const httplib::Request&, httplib::Response& response) {
        response.set_content(reports_page, "text/html; charset=utf-8");
    });

    gateway.Post("/submit", [&](const httplib::Request& request, httplib::Response& response) {
        submit(request, response, store_url, analysis_url);
    });

    gateway.Get(R"(/assignments/([A-Za-z0-9_-]{1,64})/reports)", [&](const httplib::Request& request, httplib::Response& response) {
        assignment_reports(request.matches[1].str(), response, store_url, analysis_url);
    });

    gateway.Get(R"(/artifacts/([1-9][0-9]*))", [&](const httplib::Request& request, httplib::Response& response) {
        auto store = service_client(store_url);
        forward_response(store.Get(request.path), response, "File storage service");
    });

    gateway.Get(R"(/reports/([1-9][0-9]{0,19}))", [&](const httplib::Request& request, httplib::Response& response) {
        auto analysis = service_client(analysis_url);
        forward_response(analysis.Get(request.path), response, "Analysis service");
    });

    gateway.Post(R"(/analyze/([1-9][0-9]{0,19}))", [&](const httplib::Request& request, httplib::Response& response) {
        auto analysis = service_client(analysis_url);
        forward_response(analysis.Post(request.path), response, "Analysis service");
    });

    gateway.set_exception_handler([](const auto&, auto& response, std::exception_ptr) {
        response.status = 502;
        response.set_content("Gateway could not process the service response", "text/plain");
    });

    if (!gateway.listen("0.0.0.0", 8080)) {
        std::cerr << "Cannot listen on port 8080\n";
        return 1;
    }
}
