// Домашнее задание №4, часть 3: клиент чата без потоков.
//
// Вместо отдельного потока чтения используется опрашивание (поллинг):
// клиент проверяет одновременно готовность консольного ввода и сокета.

#include <network_common.hpp>
#include <polling.hpp>

#if defined(_WIN32) || defined(WIN32)
#include <conio.h>
#endif

#include <iostream>
#include <string>
#include <vector>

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

    // Первое сообщение - имя пользователя (строка с '\n')
    const std::string greeting = name + "\n";
    send(sock, greeting.c_str(), static_cast<netsize_t>(greeting.size()), 0);

    std::cout << "Type messages ('.exit' to quit):" << std::endl;

    std::string line;
    char buffer[512];
    while (true)
    {
#if defined(_WIN32) || defined(WIN32)
        // На Windows консоль нельзя опрашивать через poll(), поэтому
        // проверяем доступность ввода неблокирующим _kbhit()
        while (_kbhit())
        {
            const int ch = _getch();
            if (ch == '\r')
            {
                std::cout << std::endl;
                if (line == ".exit")
                {
                    close(sock);
                    Cleanup();
                    return 0;
                }
                const std::string message = line + "\n";
                if (!line.empty() &&
                    send(sock, message.c_str(), static_cast<netsize_t>(message.size()), 0) <= 0)
                {
                    close(sock);
                    Cleanup();
                    return 0;
                }
                line.clear();
            }
            else if (ch == '\b')
            {
                if (!line.empty())
                {
                    line.pop_back();
                }
            }
            else if (ch >= ' ')
            {
                line.push_back(static_cast<char>(ch));
                std::cout << static_cast<char>(ch);
            }
        }

        // Опрашиваем сокет с коротким таймаутом
        pollfd_t pfd{ .fd = sock, .events = POLLIN, .revents = 0 };
        if (poll(&pfd, 1, 100) > 0)
        {
            if (pfd.revents & POLLIN)
            {
                const ssize_t bytes = recv(sock, buffer, static_cast<netsize_t>(sizeof(buffer)), 0);
                if (bytes <= 0)
                {
                    std::cout << std::endl << "Server disconnected" << std::endl;
                    break;
                }
                std::cout << std::endl;
                std::cout.write(buffer, bytes);
                std::cout << std::endl;
            }
            else if (pfd.revents & POLLNVAL)
            {
                std::cout << std::endl << "Connection lost" << std::endl;
                break;
            }
        }
#else
        // На Unix опрашиваем стандартный ввод и сокет одновременно
        std::vector<pollfd_t> fds{
            pollfd_t{ .fd = STDIN_FILENO, .events = POLLIN, .revents = 0 },
            pollfd_t{ .fd = sock, .events = POLLIN, .revents = 0 },
        };
        if (poll(fds.data(), static_cast<int>(fds.size()), -1) <= 0)
        {
            break;
        }

        if (fds[0].revents & POLLIN)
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

        if (fds[1].revents & POLLIN)
        {
            const ssize_t bytes = recv(sock, buffer, static_cast<netsize_t>(sizeof(buffer)), 0);
            if (bytes <= 0)
            {
                std::cout << std::endl << "Server disconnected" << std::endl;
                break;
            }
            std::cout.write(buffer, bytes);
            std::cout.flush();
        }
#endif
    }

    close(sock);

    Cleanup();
    return 0;
}
