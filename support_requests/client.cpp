// Домашнее задание №3: клиент системы заявок в техподдержку.
//
// Запрашивает у пользователя данные заявки, сериализует их
// и отправляет на сервер.

#include <network_common.hpp>
#include "request.hpp"

#include <iostream>
#include <string>
#include <exception>

namespace
{
    std::string ReadPriority()
    {
        while (true)
        {
            std::cout << "Priority [low / medium / high]:" << std::endl;
            std::string line;
            std::getline(std::cin, line);
            if (line == "low" || line == "medium" || line == "high")
            {
                return line;
            }
            std::cout << "Unknown priority, try again." << std::endl;
        }
    }

    float ReadHours()
    {
        while (true)
        {
            std::cout << "Resolution time in hours (for example 2.5):" << std::endl;
            std::string line;
            std::getline(std::cin, line);
            try
            {
                const float value = std::stof(line);
                if (value >= 0.0f)
                {
                    return value;
                }
            }
            catch (const std::exception&)
            {
                // повторный запрос при некорректном вводе
            }
            std::cout << "Wrong number, try again." << std::endl;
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

    std::cout << "Connected to support server. Empty name finishes the session." << std::endl;

    while (true)
    {
        std::cout << "Requester name:" << std::endl;
        std::string name;
        std::getline(std::cin, name);
        if (name.empty() || name == ".exit" || std::cin.eof())
        {
            break;
        }

        std::cout << "Problem description:" << std::endl;
        std::string description;
        std::getline(std::cin, description);

        const std::string priority = ReadPriority();
        const float hours = ReadHours();

        // Заполняем заявку, сериализуем и отправляем на сервер
        support::SupportRequest request;
        request.name = name;
        request.description = description;
        request.priority = priority;
        request.hours = hours;

        try
        {
            support::detail::SendBlob(sock, support::Serialize(request));
            std::cout << "Request sent." << std::endl;
        }
        catch (const std::exception&)
        {
            std::cerr << "Could not send request!" << std::endl;
            break;
        }
    }

    close(sock);

    Cleanup();
    return 0;
}
