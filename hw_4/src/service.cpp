#include "service.h"
#include <charconv>
#include <iostream>
#include <thread>
#include <limits>

SQLite::Database openDatabase() {
    return SQLite::Database("market.db", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE, 5000);
}

void saveEvent(SQLite::Database &db, const Json &event) {
    SQLite::Statement insert(db, "INSERT INTO outbox(payload) VALUES (?)");
    insert.bind(1, event.dump());
    insert.exec();
}

Json parseBody(const std::string &body) {
    Json result = Json::parse(body, nullptr, false);
    if (!result.is_object() || body.find('\0') != std::string::npos) {
        throw std::invalid_argument("Invalid JSON");
    }
    return result;
}

Id getPositive(const Json &body, const std::string &key) {
    auto value = body.find(key);
    if (value == body.end() || !value->is_number_unsigned() || *value == 0 ||
        value->get<std::uint64_t>() > std::numeric_limits<Id>::max()) {
        throw std::invalid_argument("Invalid " + key);
    }
    return value->get<Id>();
}

Id getUserId(const Request &request) {
    std::string value = request.get_param_value("user_id");
    Id id = 0;
    auto end = value.data() + value.size();
    auto result = std::from_chars(value.data(), end, id);
    if (result.ec != std::errc() || result.ptr != end || id <= 0 ||
        request.get_param_value_count("user_id") != 1) {
        throw std::invalid_argument("Invalid user_id");
    }
    return id;
}

void sendJson(Response &response, int status, const Json &body) {
    response.status = status;
    response.set_content(body.dump(), "application/json");
}

int runService(httplib::Server &server, const std::string &incoming,
               const std::string &outgoing, Handler handle) {
    auto db = openDatabase();
    db.exec("PRAGMA journal_mode=WAL");
    db.exec("CREATE TABLE IF NOT EXISTS outbox(id INTEGER PRIMARY KEY, payload TEXT NOT NULL)");

    server.set_payload_max_length(65536);
    server.set_exception_handler([](const Request &, Response &response, std::exception_ptr error) {
        try {
            std::rethrow_exception(error);
        } catch (const std::invalid_argument &e) {
            sendJson(response, 400, {{"error", e.what()}});
        } catch (const Json::exception &) {
            sendJson(response, 400, {{"error", "Invalid JSON"}});
        } catch (const std::exception &e) {
            std::cerr << e.what() << std::endl;
            sendJson(response, 500, {{"error", "Internal server error"}});
        }
    });

    std::jthread worker(processEvents, incoming, outgoing, handle);
    return server.listen("0.0.0.0", 8080) ? 0 : 1;
}
