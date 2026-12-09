// Демонстрация TcpClient: подключается к серверу и отправляет введённые строки.
// Запуск: bin/client_oop.exe [адрес:порт]

#include <tcp_socket.hpp>

#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    std::string address = argc > 1 ? argv[1] : "127.0.0.1";
    unsigned short port = argc > 2 ? static_cast<unsigned short>(std::stoi(argv[2])) : 12345;

    try
    {
        sysnet::TcpClient client;

        // Подключаемся к серверу
        client.Connect(address, port);
        std::cout << "Connected, start writing messages!" << std::endl;

        std::string line;
        while (true)
        {
            std::getline(std::cin, line);
            if (line == ".exit" || std::cin.eof())
            {
                break;
            }

            client.Send(line);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }

    return 0;
}
