// Домашнее задание №4, часть 3: тот же чат без потоков -
// сервер на основе опрашивания (поллинга).
//
// Все клиентские дескрипторы опрашиваются через poll(); при получении
// данных сервер выводит их и рассылает остальным клиентам.
// Дескрипторы, для которых recv вернул ошибку (INVALID_SOCKET / -1),
// удаляются из массива сразу же, как только стали не нужны.
//
// Протокол: клиент отправляет имя (первая строка), затем сообщения -
// каждая строка заканчивается символом '\n'.

#include <network_common.hpp>
#include <polling.hpp>

#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>

namespace
{
    struct ClientState
    {
        std::string name;   // пусто, пока имя не получено
        std::string pending; // накопитель строк
    };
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

    rv = listen(sock, 8);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Started listening connections on " << address << ":" << port << std::endl;

    // Дескриптор 0 - слушающий сокет, остальные - клиенты
    std::vector<pollfd_t> pollStruct{
        pollfd_t{ .fd = sock, .events = POLLIN, .revents = 0 },
    };

    // Состояние каждого клиента: дескриптор -> имя и накопитель
    std::unordered_map<socket_t, ClientState> states;

    char buffer[512];
    while (true)
    {
        const int n = poll(pollStruct.data(), static_cast<int>(pollStruct.size()), -1);
        if (n <= 0)
        {
            std::cerr << "poll interrupted" << std::endl;
            break;
        }

        // Новые подключения принимает слушающий сокет
        if (pollStruct[0].revents & POLLIN)
        {
            socket_t client = accept(sock, nullptr, nullptr);
            if (client != INVALID_SOCKET)
            {
                std::cout << "New connection" << std::endl;
                pollStruct.push_back(pollfd_t{ .fd = client, .events = POLLIN, .revents = 0 });
            }
        }

        // Данные от подключённых клиентов
        for (std::size_t i = 1; i < pollStruct.size(); ++i)
        {
            const socket_t client = pollStruct[i].fd;
            bool drop = false;

            if (pollStruct[i].revents & POLLIN)
            {
                const ssize_t bytes = recv(client, buffer, static_cast<netsize_t>(sizeof(buffer)), 0);
                if (bytes <= 0)
                {
                    drop = true;
                }
                else
                {
                    ClientState& state = states[client];
                    state.pending.append(buffer, static_cast<std::size_t>(bytes));

                    // Первая строка - имя пользователя
                    if (state.name.empty())
                    {
                        const std::size_t newline = state.pending.find('\n');
                        if (newline == std::string::npos)
                        {
                            if (state.pending.size() > 256)
                            {
                                drop = true; // имя слишком длинное
                            }
                            continue;
                        }
                        state.name = state.pending.substr(0, newline);
                        state.pending.erase(0, newline + 1);
                        std::cout << "User joined: " << state.name << std::endl;

                        // Рассылаем объявление всем остальным клиентам
                        const std::string announcement = " * " + state.name + " joined the chat *\n";
                        for (std::size_t j = 1; j < pollStruct.size(); ++j)
                        {
                            if (j != i && pollStruct[j].fd != INVALID_SOCKET &&
                                send(pollStruct[j].fd, announcement.c_str(),
                                     static_cast<netsize_t>(announcement.size()), 0) <= 0)
                            {
                                pollStruct[j].fd = INVALID_SOCKET;
                            }
                        }
                    }

                    // Разбираем накопитель на строки и рассылаем каждую
                    std::size_t newline = state.pending.find('\n');
                    while (newline != std::string::npos)
                    {
                        const std::string line = state.pending.substr(0, newline);
                        state.pending.erase(0, newline + 1);
                        newline = state.pending.find('\n');

                        if (line.empty())
                        {
                            continue;
                        }

                        std::cout << state.name << ": " << line << std::endl;

                        // Часть 2: сообщение уходит всем остальным клиентам
                        const std::string message = state.name + ": " + line + "\n";
                        for (std::size_t j = 1; j < pollStruct.size(); ++j)
                        {
                            if (j != i && pollStruct[j].fd != INVALID_SOCKET &&
                                send(pollStruct[j].fd, message.c_str(),
                                     static_cast<netsize_t>(message.size()), 0) <= 0)
                            {
                                pollStruct[j].fd = INVALID_SOCKET;
                            }
                        }
                    }
                }
            }
            else if (pollStruct[i].revents & POLLNVAL)
            {
                // Некорректный дескриптор - тоже удаляем
                drop = true;
            }

            // Моментальное удаление неиспользуемых дескрипторов
            if (drop)
            {
                auto it = states.find(client);
                if (it != states.end() && !it->second.name.empty())
                {
                    std::cout << "User left: " << it->second.name << std::endl;
                }
                else
                {
                    std::cout << "Client disconnected" << std::endl;
                }
                states.erase(client);
                close(client);
                pollStruct[i].fd = INVALID_SOCKET;
            }
        }

        // Удаляем помеченные дескрипторы из массива опрашивания
        // (слушающий сокет имеет дескриптор >= 0, поэтому он останется)
        std::erase_if(pollStruct, [](const pollfd_t& item) { return item.fd == INVALID_SOCKET; });
    }

    close(sock);

    Cleanup();
    return 0;
}
