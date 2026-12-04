#include "http.hpp"
#include <ws2tcpip.h>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
int main(int argc, char* argv[]) {
    //БЕРЁМ АРГУМЕНТЫ
    if (argc != 1 && argc != 4) return 1;
    const std::string host = argc == 4 ? argv[1] : "example.com";
    const std::string port = argc == 4 ? argv[2] : "80";
    const std::string path = argc == 4 ? argv[3] : "/";

    //ЗАПУСКАЕМ WINSOCK
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return 1;

    //ИЩЕМ АДРЕСА СЕРВЕРА
    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &addresses) != 0) return 1;

    //ПОДКЛЮЧАЕМСЯ
    SOCKET connection = INVALID_SOCKET;
    for (addrinfo* address = addresses; address; address = address->ai_next) {
        connection = socket(address->ai_family, SOCK_STREAM, IPPROTO_TCP);
        if (connection == INVALID_SOCKET) continue;
        if (connect(connection, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0) break;
        closesocket(connection);
        connection = INVALID_SOCKET;
    }
    freeaddrinfo(addresses);
    if (connection == INVALID_SOCKET) return 1;

    //СОБИРАЕМ GET
    const std::string authority = port == "80" ? host : host + ':' + port;
    const std::string request = "GET " + path + " HTTP/1.1\r\nHost: " + authority + "\r\nConnection: close\r\n\r\n";
    int received = SOCKET_ERROR;
    char buffer[4096];
    _setmode(_fileno(stdout), _O_BINARY);

    //ОТПРАВЛЯЕМ ЗАПРОС И ЧИТАЕМ ОТВЕТ
    if (sendAll(connection, request)) {
        while ((received = recv(connection, buffer, sizeof(buffer), 0)) > 0)
            std::fwrite(buffer, 1, received, stdout);
    }

    //ЗАКРЫВАЕМ СОЕДИНЕНИЕ
    closesocket(connection);
    WSACleanup();
    return received == 0 ? 0 : 1;
}
