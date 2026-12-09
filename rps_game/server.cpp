// Домашнее задание №2: игра "Камень-ножницы-бумага" для двух игроков.
//
// Сервер ждёт подключения двух игроков по очереди, принимает от каждого
// выбранный жест (одна буква: R - камень, P - бумага, S - ножницы),
// определяет победителя и отправляет каждому клиенту его состояние:
// победа, поражение или ничья.

#include <network_common.hpp>

#include <iostream>
#include <string>
#include <array>

namespace
{
    // Символы жестов и человекочитаемые названия
    constexpr char kRock = 'R';
    constexpr char kPaper = 'P';
    constexpr char kScissors = 'S';

    std::string GestureName(char gesture)
    {
        switch (gesture)
        {
        case kRock: return "rock";
        case kPaper: return "paper";
        case kScissors: return "scissors";
        default: return "?";
        }
    }

    // Определяет состояние игрока 1 по жестам обоих игроков
    std::string Judge(char first, char second)
    {
        if (first == second)
        {
            return "draw";
        }
        const std::array<std::pair<char, char>, 3> wins = {{
            {kRock, kScissors},      // камень бьёт ножницы
            {kScissors, kPaper},     // ножницы бьют бумагу
            {kPaper, kRock},         // бумага бьёт камень
        }};
        for (const auto& [winner, loser] : wins)
        {
            if (first == winner && second == loser)
            {
                return "win";
            }
        }
        return "lose";
    }

    // Читает ровно один символ жеста из соединения
    bool ReceiveGesture(socket_t client, char& gesture)
    {
        char data = 0;
        ssize_t bytes = recv(client, &data, 1, 0);
        if (bytes <= 0)
        {
            return false;
        }
        gesture = data;
        return true;
    }

    void SendResult(socket_t client, const std::string& result)
    {
        send(client, result.c_str(), static_cast<netsize_t>(result.size()), 0);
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

    // В очереди могут ждать оба игрока
    rv = listen(sock, 2);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Started listening connections on " << address << ":" << port << std::endl;

    while (true)
    {
        // Ждём подключения обоих игроков
        socket_t player1 = accept(sock, nullptr, nullptr);
        if (player1 == INVALID_SOCKET)
        {
            std::cerr << "Error accepting player 1: " << strerror( errno ) << std::endl;
            break;
        }
        std::cout << "Player 1 connected" << std::endl;

        socket_t player2 = accept(sock, nullptr, nullptr);
        if (player2 == INVALID_SOCKET)
        {
            std::cerr << "Error accepting player 2: " << strerror( errno ) << std::endl;
            close(player1);
            break;
        }
        std::cout << "Player 2 connected" << std::endl;

        // Принимаем жесты от обоих игроков
        char gesture1 = 0;
        char gesture2 = 0;
        bool got1 = ReceiveGesture(player1, gesture1);
        bool got2 = ReceiveGesture(player2, gesture2);

        if (got1 && got2)
        {
            std::cout << "Player 1 shows " << GestureName(gesture1) << ", player 2 shows "
                      << GestureName(gesture2) << std::endl;

            // Обрабатываем вывод и определяем победителя
            const std::string state1 = Judge(gesture1, gesture2);

            // Отправляем каждому клиенту его состояние
            SendResult(player1, state1 == "win" ? "You win!" : state1 == "lose" ? "You lose." : "Draw.");
            SendResult(player2, state1 == "lose" ? "You win!" : state1 == "win" ? "You lose." : "Draw.");
        }
        else
        {
            // Один из игроков отключился до отправки жеста
            const std::string message = "Opponent disconnected, round cancelled.";
            if (got1)
            {
                SendResult(player1, message);
            }
            if (got2)
            {
                SendResult(player2, message);
            }
        }

        close(player1);
        close(player2);
    }

    close(sock);

    Cleanup();
    return 0;
}
