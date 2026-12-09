// Демонстрация TcpServer: принимает подключения и печатает всё,
// что приходит от клиентов. Запуск: bin/server_oop.exe [адрес] [порт]

#include <tcp_socket.hpp>

#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    std::string address = argc > 1 ? argv[1] : "127.0.0.1";
    unsigned short port = argc > 2 ? static_cast<unsigned short>(std::stoi(argv[2])) : 12345;

    try
    {
        sysnet::TcpServer server;

        // Закрепляем сокет за адресом и начинаем слушать
        server.Bind(address, port);
        server.Listen(1);

        std::cout << "Started listening connections on " << address << ":" << port << std::endl;

        // Сервер принимает подключения последовательно
        while (true)
        {
            sysnet::TcpClient client = server.Accept();
            std::cout << "Client connected" << std::endl;

            while (true)
            {
                std::string data = client.Receive();
                if (data.empty())
                {
                    std::cout << "Client disconnected" << std::endl;
                    break;
                }

                std::cout << "Received: " << data << std::endl;
            }
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }

    return 0;
}
