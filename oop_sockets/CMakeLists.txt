# Подпроект домашнего задания №1: ООП-интерфейс сокетов
project(oop_sockets)

# Библиотека с классами TcpSocket / TcpClient / TcpServer (заголовочная).
# При желании можно добавить tcp_socket.cpp и сделать библиотеку статической.
add_library(tcp_socket INTERFACE)
target_include_directories(tcp_socket INTERFACE ${CMAKE_SOURCE_DIR}/include)
if (WIN32)
    target_link_libraries(tcp_socket INTERFACE ws2_32)
endif()

add_executable(server_oop
    server.cpp
)
target_link_libraries(server_oop PRIVATE tcp_socket)

add_executable(client_oop
    client.cpp
)
target_link_libraries(client_oop PRIVATE tcp_socket)
