// Домашнее задание №2: клиент игры "Камень-ножницы-бумага".
//
// Клиент подключается к серверу, отправляет свой выбор жеста
// (К - камень, Н - ножницы, Б - бумага) и ждёт от сервера
// состояние игрока: победа, поражение или ничья.

#include <network_common.hpp>

#include <iostream>
#include <string>
#include <cstring>
#include <exception>

namespace
{
    // Жест кодируется одной латинской буквой, чтобы не зависеть
    // от кодировки консоли: K - камень, N - ножницы, B - бумага
    char EncodeGesture(const std::string& input)
    {
        if (input.empty())
        {
            return 0;
        }
        switch (input[0])
        {
        case 'K': case 'k': case 'R': case 'r': return 'R'; // камень
        case 'N': case 'n': case 'S': case 's': return 'S'; // ножницы
        case 'B': case 'b': case 'P': case 'p': return 'P'; // бумага
        default: return 0;
        }
    }
}

int main()
{
    Startup();

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating socket: " << strerror( errno ) << std::endl;
        return 1;
    }

    std::string address = "127.0.0.1";
    short port = 12345;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    int rv = connect(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error connecting to server: " << strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Connected. Enter your gesture (K - rock, N - scissors, B - paper):" << std::endl;

    std::string line;
    char gesture = 0;
    while (gesture == 0)
    {
        std::getline(std::cin, line);
        if (std::cin.eof())
        {
            close(sock);
            Cleanup();
            return 0;
        }
        gesture = EncodeGesture(line);
        if (gesture == 0)
        {
            std::cout << "Unknown gesture, try again (K / N / B):" << std::endl;
        }
    }

    // Отправляем свой выбор на сервер
    send(sock, &gesture, 1, 0);

    // Ждём от сервера состояние игрока
    char data[64];
    ssize_t bytes = recv(sock, data, static_cast<netsize_t>(sizeof(data)), 0);
    if (bytes <= 0)
    {
        std::cerr << "Server disconnected without a result" << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    std::cout << "Result: ";
    std::cout.write(data, bytes);
    std::cout << std::endl;

    close(sock);

    Cleanup();
    return 0;
}
