#include "service.h"
#include <hiredis/hiredis.h>
#include <iostream>
#include <string_view>
#include <memory>
#include <thread>

using namespace std::chrono_literals;

using Connection = std::unique_ptr<redisContext, decltype(&redisFree)>;
using Reply = std::unique_ptr<redisReply, decltype(&freeReplyObject)>;

template<typename... Args>
Reply command(redisContext *connection, const char *format, Args... args) {
    auto result = static_cast<redisReply *>(redisCommand(connection, format, args...));
    Reply reply(result, freeReplyObject);
    if (!reply) {
        throw std::runtime_error(connection->errstr);
    }
    if (reply->type == REDIS_REPLY_ERROR) {
        throw std::runtime_error(reply->str);
    }
    return reply;
}

bool publishEvent(SQLite::Database &db, redisContext *connection, const std::string &stream) {
    SQLite::Statement select(db, "SELECT id, payload FROM outbox ORDER BY id LIMIT 1");
    if (!select.executeStep()) {
        return false;
    }
    Id id = select.getColumn(0).getInt64();
    std::string payload = select.getColumn(1).getString();
    select.reset();

    command(connection, "XADD %s * payload %s", stream.c_str(), payload.c_str());
    SQLite::Statement remove(db, "DELETE FROM outbox WHERE id = ?");
    remove.bind(1, id);
    remove.exec();
    return true;
}

void rejectEvent(redisContext *connection, const std::string &stream,
                 const char *id, const char *reason) {
    const char *script = R"(
        local entry = redis.call('XRANGE', KEYS[1], ARGV[1], ARGV[1])[1]
        if entry then
            local fields = entry[2]
            if #fields ~= 2 or fields[1] ~= 'payload' then
                fields = {'fields', cjson.encode(fields)}
            end
            redis.call('XADD', KEYS[2], '*', 'source_id', ARGV[1], 'reason', ARGV[2], fields[1], fields[2])
            redis.call('XDEL', KEYS[1], ARGV[1])
        end
    )";
    command(connection, "EVAL %s 2 %s %s:invalid %s %s", script, stream.c_str(), stream.c_str(), id, reason);
}

bool receiveEvent(SQLite::Database &db, redisContext *connection, const std::string &stream,
                  Handler handle) {
    auto events = command(connection, "XRANGE %s - + COUNT 1", stream.c_str());
    if (events->elements == 0) {
        return false;
    }
    auto event = events->element[0];
    auto fields = event->element[1];
    auto id = event->element[0]->str;
    try {
        auto key = fields->element[0];
        if (fields->elements != 2 || std::string_view(key->str, key->len) != "payload") {
            throw std::invalid_argument("Expected a single payload field");
        }
        auto payload = fields->element[1];
        handle(db, parseBody(std::string(payload->str, payload->len)));
    } catch (const std::invalid_argument &e) {
        rejectEvent(connection, stream, id, e.what());
        return true;
    }
    command(connection, "XDEL %s %s", stream.c_str(), id);
    return true;
}

void processEvents(std::stop_token stop, std::string incoming, std::string outgoing, Handler handle) {
    auto db = openDatabase();
    timeval timeout{2, 0};
    while (!stop.stop_requested()) {
        try {
            Connection connection(redisConnectWithTimeout("broker", 6379, timeout), redisFree);
            if (!connection || connection->err || redisSetTimeout(connection.get(), timeout) != REDIS_OK) {
                throw std::runtime_error("Broker unavailable");
            }
            while (!stop.stop_requested()) {
                bool sent = publishEvent(db, connection.get(), outgoing);
                bool received = receiveEvent(db, connection.get(), incoming, handle);
                if (!sent && !received) {
                    std::this_thread::sleep_for(50ms);
                }
            }
        } catch (const std::exception &e) {
            std::cerr << e.what() << std::endl;
            std::this_thread::sleep_for(1s);
        }
    }
}
