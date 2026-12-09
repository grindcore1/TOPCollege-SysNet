// Домашнее задание №4, часть 2: клиент чата.
//
// Клиент отправляет имя и сообщения, а поток сообщений от сервера
// принимает асинхронно в отдельном потоке.

#include <network_common.hpp>

#include <iostream>
#include <string>
#include <thread>
#include <atomic>

namespace
{
    std::atomic_bool run = true;

    // Отдельный поток: асинхронный приём сообщений от сервера
    void ReceiveLoop(socket_t sock)
    {
        char buffer[512];
        while (run)
        {
            ssize_t bytes = recv(sock, buffer, static_cast<netsize_t>(sizeof(buffer)), 0);
            if (bytes <= 0)
            {
                break;
            }

            // Сообщения приходят строками с '\n' от сервера
            std::cout.write(buffer, bytes);
            std::cout.flush();
        }
        run = false;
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

    std::cout << "Connected. Enter your nickname:" << std::endl;

    std::string name;
    std::getline(std::cin, name);
    if (name.empty() || std::cin.eof())
    {
        close(sock);
        Cleanup();
        return 0;
    }

    // Отправляем имя серверу (строка с '\n' - протокол чата)
    const std::string greeting = name + "\n";
    send(sock, greeting.c_str(), static_cast<netsize_t>(greeting.size()), 0);

    // Запускаем поток приёма сообщений
    std::thread receiver(ReceiveLoop, sock);

    std::cout << "Type messages ('.exit' to quit):" << std::endl;
    std::string line;
    while (run)
    {
        if (!std::getline(std::cin, line) || line == ".exit")
        {
            break;
        }
        const std::string message = line + "\n";
        if (send(sock, message.c_str(), static_cast<netsize_t>(message.size()), 0) <= 0)
        {
            break;
        }
    }

    // Завершаем приёмный поток: отключение сокета снимает recv с блокировки
    run = false;
#if defined(_WIN32) || defined(WIN32)
    shutdown(sock, SD_BOTH);
#else
    shutdown(sock, SHUT_RDWR);
#endif
    close(sock);
    if (receiver.joinable())
    {
        receiver.join();
    }

    Cleanup();
    return 0;
}
