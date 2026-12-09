# Подпроект домашнего задания №2: игра "Камень-ножницы-бумага"
project(rps_game)

add_executable(server_rps
    server.cpp
)

add_executable(client_rps
    client.cpp
)

# На Windows нужны ws2_32 (Winsock); MinGW не поддерживает #pragma comment(lib, ...)
if (WIN32)
    target_link_libraries(server_rps PRIVATE ws2_32)
    target_link_libraries(client_rps PRIVATE ws2_32)
endif()
