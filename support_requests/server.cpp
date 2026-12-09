// Домашнее задание №3: сервер системы заявок в техподдержку.
//
// Принимает сериализованные заявки, десериализует их и выводит
// в консоль, а также дублирует в файл requests.log.

#include <network_common.hpp>
#include "request.hpp"

#include <iostream>
#include <fstream>
#include <string>
#include <exception>

namespace
{
    void PrintRequest(const support::SupportRequest& request, std::ostream& out)
    {
        out << "Request received:" << std::endl;
        out << "  Name:        " << request.name << std::endl;
        out << "  Description: " << request.description << std::endl;
        out << "  Priority:    " << request.priority << std::endl;
        out << "  Hours:       " << request.hours << std::endl;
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

    int rv = bind(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error binding socket: " << strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    rv = listen(sock, 1);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Started listening connections on " << address << ":" << port << std::endl;

    socket_t client = accept(sock, nullptr, nullptr);
    if (client == INVALID_SOCKET)
    {
        std::cerr << "Error accepting client: " << strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Client connected" << std::endl;

    // Дополнительно: дублируем заявки в файл
    std::ofstream log("requests.log", std::ios::app);

    while (true)
    {
        try
        {
            const support::SupportRequest request =
                support::Deserialize(support::detail::ReceiveBlob(client));

            PrintRequest(request, std::cout);
            if (log.is_open())
            {
                PrintRequest(request, log);
                log.flush();
            }
        }
        catch (const std::exception&)
        {
            std::cout << "Client disconnected" << std::endl;
            break;
        }
    }

    close(client);
    close(sock);

    Cleanup();
    return 0;
}
