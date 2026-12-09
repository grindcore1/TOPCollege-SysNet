#pragma once

// Домашнее задание №1: ООП-интерфейс сокетов.
//
// TcpSocket - базовый класс, который выполняет работу сокета по интерфейсу
// сокетов Беркли. С помощью концепции RAII время жизни сокета закреплено за
// временем жизни объекта: дескриптор создаётся в конструкторе и закрывается
// в деструкторе.
//
// TcpClient и TcpServer наследуются от TcpSocket приватно и открывают наружу
// только необходимый им интерфейс с помощью ключевого слова using:
// клиент может подключаться, отправлять и получать данные,
// сервер - слушать, принимать подключения, отправлять и получать данные.
//
// Во внешнем интерфейсе нет низкоуровневых примитивов: ни указателей,
// ни сишных массивов и строк - только std::string и std::vector.

#ifndef TCP_SOCKET_HPP
#define TCP_SOCKET_HPP

#include <network_common.hpp>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <cstring>
#include <cstddef>
#include <iterator>

namespace sysnet
{

namespace detail
{
    // Единая инициализация сетевой подсистемы (Winsock на Windows).
    // static local в inline-функции гарантирует инициализацию ровно один раз.
    inline void EnsureNetworkInitialized()
    {
        static const bool initialized = []
        {
#if defined(_WIN32) || defined(WIN32)
            WSADATA data{};
            return WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
            return true;
#endif
        }();

        if (!initialized)
        {
            throw std::runtime_error("Network subsystem initialization failed");
        }
    }

    inline std::string LastErrorMessage()
    {
#if defined(_WIN32) || defined(WIN32)
        return "code " + std::to_string(WSAGetLastError());
#else
        return std::strerror(errno);
#endif
    }
}

class TcpSocket
{
public:
    // Создаёт дескриптор потокового сокета (TCP, интерфейс Беркли)
    TcpSocket()
    {
        detail::EnsureNetworkInitialized();
        handle_ = socket(AF_INET, SOCK_STREAM, 0);
        if (handle_ == INVALID_SOCKET)
        {
            throw std::runtime_error("Error creating socket: " + detail::LastErrorMessage());
        }
    }

    // RAII: сокет закрывается вместе с объектом
    virtual ~TcpSocket()
    {
        if (handle_ != INVALID_SOCKET)
        {
            close(handle_);
            handle_ = INVALID_SOCKET;
        }
    }

    // Некопируемый, но перемещаемый ресурс
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    TcpSocket(TcpSocket&& other) noexcept
        : handle_(std::exchange(other.handle_, INVALID_SOCKET))
    {
    }

    TcpSocket& operator=(TcpSocket&& other) noexcept
    {
        if (this != &other)
        {
            if (handle_ != INVALID_SOCKET)
            {
                close(handle_);
            }
            handle_ = std::exchange(other.handle_, INVALID_SOCKET);
        }
        return *this;
    }

    // Закрепляет сокет за адресом и портом
    void Bind(const std::string& address, unsigned short port)
    {
        sockaddr_in addr = MakeAddress(address, port);
        if (bind(handle_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1)
        {
            throw std::runtime_error("Error binding socket: " + detail::LastErrorMessage());
        }
    }

    // Начинает прослушивание сокета на предмет входящих подключений
    void Listen(int backlog = 5)
    {
        if (listen(handle_, backlog) == -1)
        {
            throw std::runtime_error("Error listening socket: " + detail::LastErrorMessage());
        }
    }

    // Принимает входящее подключение и возвращает сокет соединения
    TcpSocket Accept()
    {
        socket_t accepted = accept(handle_, nullptr, nullptr);
        if (accepted == INVALID_SOCKET)
        {
            throw std::runtime_error("Error accepting client: " + detail::LastErrorMessage());
        }
        return TcpSocket(accepted);
    }

    // Подключается к серверу по адресу
    void Connect(const std::string& address, unsigned short port)
    {
        sockaddr_in addr = MakeAddress(address, port);
        if (connect(handle_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1)
        {
            throw std::runtime_error("Error connecting to server: " + detail::LastErrorMessage());
        }
    }

    // Отправляет строку целиком (send может передать данные частично - поэтому цикл)
    void Send(const std::string& data)
    {
        SendRange(data.begin(), data.end());
    }

    // Отправляет содержимое вектора целиком
    void Send(const std::vector<char>& data)
    {
        SendRange(data.begin(), data.end());
    }

    // Принимает очередной кусок данных. Пустая строка означает,
    // что соединение закрыто другой стороной
    std::string Receive()
    {
        char buffer[512];
        ssize_t bytes = recv(handle_, buffer, static_cast<netsize_t>(sizeof(buffer)), 0);
        if (bytes <= 0)
        {
            return {};
        }
        return std::string(buffer, static_cast<std::size_t>(bytes));
    }

protected:
    // Создаёт объект поверх уже существующего дескриптора (для Accept)
    explicit TcpSocket(socket_t handle)
        : handle_(handle)
    {
    }

    socket_t Handle() const noexcept
    {
        return handle_;
    }

private:
    template <typename Iterator>
    void SendRange(Iterator begin, Iterator end)
    {
        while (begin != end)
        {
            ssize_t bytes = send(handle_, &(*begin), static_cast<netsize_t>(std::distance(begin, end)), 0);
            if (bytes <= 0)
            {
                throw std::runtime_error("Error sending data: " + detail::LastErrorMessage());
            }
            std::advance(begin, bytes);
        }
    }

    sockaddr_in MakeAddress(const std::string& address, unsigned short port) const
    {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
        {
            throw std::runtime_error("Error: wrong IP address format");
        }
        return addr;
    }

    socket_t handle_ = INVALID_SOCKET;
};

// Клиент: доступен только подключение и обмен данными
class TcpClient : private TcpSocket
{
public:
    TcpClient() = default;

    using TcpSocket::Connect;
    using TcpSocket::Send;
    using TcpSocket::Receive;

private:
    friend class TcpServer;

    // Забирает дескриптор принятого сервером соединения
    explicit TcpClient(TcpSocket&& base)
        : TcpSocket(std::move(base))
    {
    }
};

// Сервер: доступны только прослушивание, приём подключений и обмен данными
class TcpServer : private TcpSocket
{
public:
    TcpServer() = default;

    using TcpSocket::Bind;
    using TcpSocket::Listen;
    using TcpSocket::Send;
    using TcpSocket::Receive;

    // Принимает входящее подключение. Соединение представлено клиентским
    // сокетом, у которого доступны только отправка и приём данных
    TcpClient Accept()
    {
        return TcpClient(TcpSocket::Accept());
    }
};

} // namespace sysnet

#endif // TCP_SOCKET_HPP
