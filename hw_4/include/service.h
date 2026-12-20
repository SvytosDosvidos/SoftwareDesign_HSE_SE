#pragma once

#include <SQLiteCpp/SQLiteCpp.h>
#include <nlohmann/json.hpp>
#include <stop_token>
#include <httplib.h>
#include <cstdint>

using Json = nlohmann::json;
using Id = std::int64_t;
using Request = httplib::Request;
using Response = httplib::Response;
using Handler = void (*)(SQLite::Database &, const Json &);

SQLite::Database openDatabase();
Json parseBody(const std::string &body);
Id getPositive(const Json &body, const std::string &key);
void saveEvent(SQLite::Database &db, const Json &event);
void processEvents(std::stop_token stop, std::string incoming, std::string outgoing, Handler handle);

Id getUserId(const Request &request);
void sendJson(Response &response, int status, const Json &body);
int runService(httplib::Server &server, const std::string &incoming,
               const std::string &outgoing, Handler handle);
