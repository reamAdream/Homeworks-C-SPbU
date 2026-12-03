#include "http.hpp"

#include <chrono>
#include <iostream>

int main() {
    constexpr int repetitions = 1000;
    std::cout << "Body bytes\tResponses\tTotal ms\tus per response\n";
    for (const int bytes : {1024, 65536, 1048576}) {
        const std::string body(bytes, 'x');
        std::size_t totalBytes = 0;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < repetitions; ++i) {
            const auto response = buildResponse("HTTP/1.1 200 OK\r\n", body, "application/octet-stream");
            totalBytes += response.size();
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;
        const auto milliseconds = std::chrono::duration<double, std::milli>(elapsed).count();
        std::cout << bytes << '\t' << repetitions << '\t' << milliseconds << '\t'
                  << milliseconds * 1000 / repetitions << '\n';

        if (totalBytes <= body.size() * repetitions) {
            return 1;
        }
    }
}
