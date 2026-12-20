#include "service.h"
#include <limits>

void createAccount(const Request &request, Response &response) {
    Id userId = getUserId(request);
    auto db = openDatabase();
    SQLite::Statement insert(db, "INSERT INTO accounts(user_id) VALUES (?) ON CONFLICT DO NOTHING");
    insert.bind(1, userId);
    if (insert.exec() == 0) {
        sendJson(response, 409, {{"error", "Account already exists"}});
        return;
    }
    sendJson(response, 201, {{"user_id", userId}, {"balance", 0}});
}

void getBalance(const Request &request, Response &response) {
    Id userId = getUserId(request);
    auto db = openDatabase();
    SQLite::Statement select(db, "SELECT balance FROM accounts WHERE user_id = ?");
    select.bind(1, userId);
    if (!select.executeStep()) {
        sendJson(response, 404, {{"error", "Account not found"}});
        return;
    }
    sendJson(response, 200, {{"user_id", userId}, {"balance", select.getColumn(0).getInt64()}});
}

void topUp(const Request &request, Response &response) {
    Id userId = getUserId(request);
    Id amount = getPositive(parseBody(request.body), "amount");
    auto db = openDatabase();
    SQLite::Transaction transaction(db);
    SQLite::Statement update(db, "UPDATE accounts SET balance = balance + ? "
                                 "WHERE user_id = ? AND balance <= ? RETURNING balance");
    update.bind(1, amount);
    update.bind(2, userId);
    update.bind(3, std::numeric_limits<Id>::max() - amount);
    if (update.executeStep()) {
        Id balance = update.getColumn(0).getInt64();
        update.executeStep();
        transaction.commit();
        sendJson(response, 200, {{"user_id", userId}, {"balance", balance}});
        return;
    }

    SQLite::Statement select(db, "SELECT 1 FROM accounts WHERE user_id = ?");
    select.bind(1, userId);
    if (select.executeStep()) {
        sendJson(response, 409, {{"error", "Balance limit exceeded"}});
    } else {
        sendJson(response, 404, {{"error", "Account not found"}});
    }
}

void payOrder(SQLite::Database &db, const Json &event) {
    Id orderId = getPositive(event, "order_id");
    Id userId = getPositive(event, "user_id");
    Id amount = getPositive(event, "amount");
    SQLite::Transaction transaction(db);
    SQLite::Statement insert(db, "INSERT INTO inbox(order_id) VALUES (?) ON CONFLICT DO NOTHING");
    insert.bind(1, orderId);
    if (insert.exec() == 0) {
        transaction.commit();
        return;
    }

    SQLite::Statement debit(db, "UPDATE accounts SET balance = balance - ? "
                                "WHERE user_id = ? AND balance >= ?");
    debit.bind(1, amount);
    debit.bind(2, userId);
    debit.bind(3, amount);
    bool success = debit.exec() == 1;
    saveEvent(db, {{"order_id", orderId}, {"success", success}});
    transaction.commit();
}

int main() {
    auto db = openDatabase();
    db.exec("CREATE TABLE IF NOT EXISTS accounts("
            "user_id INTEGER PRIMARY KEY, balance INTEGER NOT NULL DEFAULT 0 CHECK(balance >= 0))");
    db.exec("CREATE TABLE IF NOT EXISTS inbox(order_id INTEGER PRIMARY KEY)");

    httplib::Server server;
    server.Post("/accounts", createAccount);
    server.Post("/accounts/top-up", topUp);
    server.Get("/accounts/balance", getBalance);
    return runService(server, "payment_requests", "payment_results", payOrder);
}
