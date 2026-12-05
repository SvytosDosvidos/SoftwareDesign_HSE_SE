#include <iostream>
#include "../third_party/httplib.h"

//gateway.cpp

void accpetSubmission(const httplib::Request& req, httplib::Response& res) {
    std::cout << req.body << '\n';
    res.set_content("OK", "text/plain");
}

int main() {
    httplib::Server server;
    server.Post("/submit", accpetSubmission);
    server.listen("127.0.0.1", 8080);
}