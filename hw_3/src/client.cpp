#include <iostream>
#include "../third_party/httplib.h"

int main() {
    httplib::Client client("127.0.0.1", 8080);

    auto reply = client.Post("/print", "hello", "text/plain");

    if(!reply) {
        std::cerr << "Could not get a response\n";
        return 1;
    }

    std::cout << "Server replied: " << reply->body << '\n';
}