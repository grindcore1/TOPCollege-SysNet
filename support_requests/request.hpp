#pragma once

#ifndef SUPPORT_REQUEST_HPP
#define SUPPORT_REQUEST_HPP

// Домашнее задание №3: заявки в техподдержку.
//
// Структура заявки и её сериализация/десериализация в поток байт
// для передачи по сети. Все многобайтовые числа передаются
// в сетевом порядке байт (Big-Endian), строки - с префиксом длины.

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <network_common.hpp>

namespace support
{

struct SupportRequest
{
    std::string name;        // имя заявителя
    std::string description; // описание проблемы
    std::string priority;    // приоритет: low / medium / high
    float hours = 0.0f;      // время решения в часах
};

namespace detail
{
    inline void AppendUint32(std::string& out, std::uint32_t value)
    {
        const std::uint32_t net = htonl(value);
        out.append(reinterpret_cast<const char*>(&net), sizeof(net));
    }

    inline void AppendString(std::string& out, const std::string& value)
    {
        AppendUint32(out, static_cast<std::uint32_t>(value.size()));
        out.append(value);
    }

    // Отправляет поток байт с префиксом длины (по образцу serialized_data.hpp)
    inline void SendBlob(socket_t sock, const std::string& blob)
    {
        const std::uint32_t net = htonl(static_cast<std::uint32_t>(blob.size()));
        if (send(sock, reinterpret_cast<const char*>(&net), sizeof(net), 0) <= 0)
        {
            throw std::exception{};
        }
        if (!blob.empty() &&
            send(sock, blob.data(), static_cast<netsize_t>(blob.size()), 0) <= 0)
        {
            throw std::exception{};
        }
    }

    // Принимает поток байт с префиксом длины
    inline std::string ReceiveBlob(socket_t sock)
    {
        std::uint32_t net = 0;
        if (recv(sock, reinterpret_cast<char*>(&net), sizeof(net), 0) <= 0)
        {
            throw std::exception{};
        }
        const std::uint32_t size = ntohl(net);

        std::string blob(size, '\0');
        if (size > 0 &&
            recv(sock, blob.data(), size, 0) <= 0)
        {
            throw std::exception{};
        }
        return blob;
    }
}

// Сериализует заявку в поток байт
inline std::string Serialize(const SupportRequest& request)
{
    std::string blob;
    detail::AppendString(blob, request.name);
    detail::AppendString(blob, request.description);
    detail::AppendString(blob, request.priority);

    // float передаётся как 32-битное целое с его битовыми представлением
    static_assert(sizeof(float) == sizeof(std::uint32_t), "float must be 32-bit");
    std::uint32_t bits = 0;
    std::memcpy(&bits, &request.hours, sizeof(bits));
    detail::AppendUint32(blob, bits);

    return blob;
}

namespace detail
{
    inline std::uint32_t ReadUint32(const std::string& blob, std::size_t& pos)
    {
        if (pos + sizeof(std::uint32_t) > blob.size())
        {
            throw std::runtime_error("Corrupted request data");
        }
        std::uint32_t net = 0;
        std::memcpy(&net, blob.data() + pos, sizeof(net));
        pos += sizeof(net);
        return ntohl(net);
    }

    inline std::string ReadString(const std::string& blob, std::size_t& pos)
    {
        const std::uint32_t size = ReadUint32(blob, pos);
        if (pos + size > blob.size())
        {
            throw std::runtime_error("Corrupted request data");
        }
        std::string value = blob.substr(pos, size);
        pos += size;
        return value;
    }
}

// Восстанавливает заявку из потока байт
inline SupportRequest Deserialize(const std::string& blob)
{
    SupportRequest request;
    std::size_t pos = 0;

    request.name = detail::ReadString(blob, pos);
    request.description = detail::ReadString(blob, pos);
    request.priority = detail::ReadString(blob, pos);

    const std::uint32_t bits = detail::ReadUint32(blob, pos);
    std::memcpy(&request.hours, &bits, sizeof(request.hours));

    return request;
}

} // namespace support

#endif // SUPPORT_REQUEST_HPP
