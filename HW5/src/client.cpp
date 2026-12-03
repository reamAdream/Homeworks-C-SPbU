#include "http.hpp"

#include <ws2tcpip.h>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <iostream>

int main(int argc, char* argv[]) {
    std::string host = "example.com";
    std::string port = "80";
    std::string path = "/";

    if (argc == 4) {
        host = argv[1];
        port = argv[2];
        path = argv[3];
    } else if (argc != 1) {
        std::cerr << "Usage: client [host port path]\n";
        return 1;
    }

    WSADATA data{};
    int error = WSAStartup(MAKEWORD(2, 2), &data);
    if (error != 0) {
        std::cerr << "WSAStartup: " << error << '\n';
        return 1;
    }

    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    error = getaddrinfo(host.c_str(), port.c_str(), &hints, &addresses);
    if (error != 0) {
        std::cerr << "DNS (" << host << "): " << error << '\n';
        WSACleanup();
        return 1;
    }

    // A hostname can have several addresses. Try them in order.
    SOCKET connection = INVALID_SOCKET;
    for (addrinfo* address = addresses; address != nullptr; address = address->ai_next) {
        connection = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (connection == INVALID_SOCKET) {
            error = WSAGetLastError();
            continue;
        }

        int result = connect(connection, address->ai_addr, static_cast<int>(address->ai_addrlen));
        if (result == 0) {
            break;
        }

        error = WSAGetLastError();
        closesocket(connection);
        connection = INVALID_SOCKET;
    }
    freeaddrinfo(addresses);

    if (connection == INVALID_SOCKET) {
        std::cerr << "TCP (" << host << ':' << port << "): " << error << '\n';
        WSACleanup();
        return 1;
    }

    std::string request = "GET " + path + " HTTP/1.1\r\n";
    request += "Host: " + host;
    if (port != "80") {
        request += ':' + port;
    }
    request += "\r\nConnection: close\r\n\r\n";

    int result = 1;
    if (sendAll(connection, request)) {
        // Keep the bytes of the HTTP response as received, including CRLF.
        _setmode(_fileno(stdout), _O_BINARY);
        char buffer[4096];
        while (true) {
            int received = recv(connection, buffer, sizeof(buffer), 0);
            if (received == 0) {
                result = 0;
                break;
            }
            if (received == SOCKET_ERROR) {
                std::cerr << "recv: " << WSAGetLastError() << '\n';
                break;
            }
            std::cout.write(buffer, received);
        }
    } else {
        std::cerr << "send: " << WSAGetLastError() << '\n';
    }

    closesocket(connection);
    WSACleanup();
    return result;
}
