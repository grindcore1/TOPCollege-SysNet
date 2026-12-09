// Домашнее задание №4, части 1-2: многопоточный чат.
//
// Часть 1: сервер получает от каждого клиента имя пользователя
//          и поток сообщений, выводит их на экран.
// Часть 2: сервер рассылает сообщение каждого клиента всем остальным
//          клиентам. Все клиентские дескрипторы известны каждому
//          потоку (общий список под мьютексом), клиент принимает
//          сообщения асинхронно в отдельном потоке.
//
// Протокол: клиент отправляет имя (первая строка), затем сообщения -
// каждая строка заканчивается символом '\n'.

#include <network_common.hpp>

#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <csignal>

namespace
{
    std::atomic_bool run = true;
    std::mutex mutex;

    // Общий для всех потоков список клиентов: дескриптор + имя
    struct Client
    {
        socket_t sock;
        std::string name;
    };
    std::vector<Client> clients;

    // Отправляет строку всем клиентам, кроме текущего
    void Broadcast(const std::string& message, socket_t except)
    {
        std::lock_guard lock(mutex);
        for (const Client& client : clients)
        {
            if (client.sock == except)
            {
                continue;
            }
            if (send(client.sock, message.c_str(), static_cast<netsize_t>(message.size()), 0) <= 0)
            {
                std::cerr << "Failed to send message to " << client.name << std::endl;
            }
        }
    }

    // Убирает клиента из общего списка и закрывает соединение
    void RemoveClient(socket_t client)
    {
        std::lock_guard lock(mutex);
        for (std::size_t i = 0; i < clients.size(); ++i)
        {
            if (clients[i].sock == client)
            {
                clients.erase(clients.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        }
        close(client);
    }

    // Разбирает накопленный буфер на строки и публикует каждую
    void PublishLines(const std::string& name, socket_t self, std::string& pending)
    {
        std::size_t newline = pending.find('\n');
        while (newline != std::string::npos)
        {
            const std::string line = pending.substr(0, newline);
            pending.erase(0, newline + 1);
            newline = pending.find('\n');

            if (line.empty())
            {
                continue;
            }

            // Часть 1: имя пользователя и сообщения выводятся на сервере
            {
                std::lock_guard lock(mutex);
                std::cout << name << ": " << line << std::endl;
            }

            // Часть 2: сообщение рассылается всем остальным клиентам
            Broadcast(name + ": " + line + "\n", self);
        }
    }

    // Поток клиента: первая строка - имя, остальные - сообщения чата
    void HandleClient(socket_t client)
    {
        {
            std::lock_guard lock(mutex);
            clients.push_back(Client{client, {}});
        }

        std::string name;
        std::string pending;
        bool named = false;

        while (run)
        {
            char buffer[512];
            const ssize_t bytes = recv(client, buffer, static_cast<netsize_t>(sizeof(buffer)), 0);
            if (bytes <= 0)
            {
                break;
            }
            pending.append(buffer, static_cast<std::size_t>(bytes));

            if (!named)
            {
                const std::size_t newline = pending.find('\n');
                if (newline == std::string::npos)
                {
                    if (pending.size() > 256)
                    {
                        break; // имя слишком длинное
                    }
                    continue;
                }
                name = pending.substr(0, newline);
                pending.erase(0, newline + 1);
                named = true;

                {
                    std::lock_guard lock(mutex);
                    for (Client& client_info : clients)
                    {
                        if (client_info.sock == client)
                        {
                            client_info.name = name;
                        }
                    }
                    std::cout << "User joined: " << name << std::endl;
                }
                Broadcast(" * " + name + " joined the chat *\n", client);
            }

            PublishLines(name, client, pending);
        }

        const std::string left = " * " + name + " left the chat *\n";
        RemoveClient(client);
        if (named)
        {
            Broadcast(left, client);
            std::lock_guard lock(mutex);
            std::cout << "User left: " << name << std::endl;
        }
    }
}

int main()
{
    Startup();

    auto stopFunc = [](int){ run = false; };
    std::signal(SIGINT, stopFunc);
    std::signal(SIGTERM, stopFunc);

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

    rv = listen(sock, 8);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Started listening connections on " << address << ":" << port << std::endl;

    // Пул потоков: каждый клиент обрабатывается в отдельном потоке
    std::vector<std::thread> threadPool;
    while (run)
    {
        socket_t client = accept(sock, nullptr, nullptr);
        if (client == INVALID_SOCKET)
        {
            break;
        }

        {
            std::lock_guard lock(mutex);
            std::cout << "New connection" << std::endl;
        }

        threadPool.emplace_back(HandleClient, client);
    }

    // Завершение: закрываем слушающий сокет и ждём потоки
    close(sock);
    for (std::thread& thread : threadPool)
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }

    std::cout << "Finished!" << std::endl;

    Cleanup();
    return 0;
}
