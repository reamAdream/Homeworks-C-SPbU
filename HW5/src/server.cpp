#include "http.hpp"

#include <iostream>
#include <system_error>
#include <thread>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: server <root_directory>\n";
        return 1;
    }

    std::error_code pathError;
    std::filesystem::path root = std::filesystem::canonical(argv[1], pathError);
    if (pathError || !std::filesystem::is_directory(root, pathError)) {
        std::cerr << "Cannot open directory: " << argv[1] << '\n';
        return 1;
    }

    WSADATA data{};
    int error = WSAStartup(MAKEWORD(2, 2), &data);
    if (error != 0) {
        std::cerr << "WSAStartup: " << error << '\n';
        return 1;
    }

    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) {
        std::cerr << "socket: " << WSAGetLastError() << '\n';
        WSACleanup();
        return 1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    int result = bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address));
    if (result == 0) {
        result = listen(listener, SOMAXCONN);
    }
    if (result == SOCKET_ERROR) {
        std::cerr << "Cannot listen on 127.0.0.1:8080: " << WSAGetLastError() << '\n';
        closesocket(listener);
        WSACleanup();
        return 1;
    }

    std::cout << "Listening on http://127.0.0.1:8080/\n";
    while (true) {
        SOCKET client = accept(listener, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            std::cerr << "accept: " << WSAGetLastError() << '\n';
            break;
        }

        try {
            // The main thread can accept the next client right away.
            std::thread worker(handleClient, client, root);
            worker.detach();
        } catch (const std::system_error& failure) {
            closesocket(client);
            std::cerr << "Cannot start client thread: " << failure.what() << '\n';
        }
    }

    closesocket(listener);
    return 1;
}
