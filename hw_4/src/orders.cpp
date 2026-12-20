#include "service.h"

void createOrder(const Request &request, Response &response) {
    Id userId = getUserId(request);
    Json body = parseBody(request.body);
    Id amount = getPositive(body, "amount");
    std::string description = body.value("description", "");

    auto db = openDatabase();
    SQLite::Transaction transaction(db);
    SQLite::Statement insert(db, "INSERT INTO orders(user_id, amount, description) VALUES (?, ?, ?)");
    insert.bind(1, userId);
    insert.bind(2, amount);
    insert.bind(3, description);
    insert.exec();

    Id id = db.getLastInsertRowid();
    saveEvent(db, {{"order_id", id}, {"user_id", userId}, {"amount", amount}});
    transaction.commit();
    sendJson(response, 201, {{"id", id}, {"user_id", userId}, {"amount", amount},
                             {"description", description}, {"status", "NEW"}});
}

void getOrders(const Request &request, Response &response) {
    auto db = openDatabase();
    SQLite::Statement select(db, "SELECT id, amount, description, status FROM orders "
                                 "WHERE user_id = ? ORDER BY id DESC");
    Id userId = getUserId(request);
    select.bind(1, userId);
    Json orders = Json::array();
    while (select.executeStep()) {
        orders.push_back({{"id", select.getColumn(0).getInt64()}, {"user_id", userId},
                          {"amount", select.getColumn(1).getInt64()},
                          {"description", select.getColumn(2).getString()},
                          {"status", select.getColumn(3).getString()}});
    }
    sendJson(response, 200, orders);
}

void getStatus(const Request &request, Response &response) {
    auto db = openDatabase();
    SQLite::Statement select(db, "SELECT id, status FROM orders WHERE user_id = ? AND id = ?");
    select.bind(1, getUserId(request));
    select.bind(2, request.matches[1].str());
    if (!select.executeStep()) {
        sendJson(response, 404, {{"error", "Order not found"}});
        return;
    }
    sendJson(response, 200, {{"id", select.getColumn(0).getInt64()},
                             {"status", select.getColumn(1).getString()}});
}

void applyPayment(SQLite::Database &db, const Json &event) {
    if (!event.contains("success") || !event["success"].is_boolean()) {
        throw std::invalid_argument("Invalid success");
    }
    SQLite::Statement update(db, "UPDATE orders SET status = ? WHERE id = ? AND status = 'NEW'");
    update.bind(1, event["success"].get<bool>() ? "FINISHED" : "CANCELLED");
    update.bind(2, getPositive(event, "order_id"));
    update.exec();
}

int main() {
    auto db = openDatabase();
    db.exec("CREATE TABLE IF NOT EXISTS orders("
            "id INTEGER PRIMARY KEY, user_id INTEGER NOT NULL, amount INTEGER NOT NULL, "
            "description TEXT NOT NULL, status TEXT NOT NULL DEFAULT 'NEW')");
    db.exec("CREATE INDEX IF NOT EXISTS orders_user ON orders(user_id)");

    httplib::Server server;
    server.Post("/orders", createOrder);
    server.Get("/orders", getOrders);
    server.Get(R"(/orders/([1-9][0-9]*)/status)", getStatus);
    return runService(server, "payment_results", "payment_requests", applyPayment);
}
