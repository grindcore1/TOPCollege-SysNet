# Подпроект домашнего задания №3: заявки в техподдержку
project(support_requests)

# Используем класс Data из примера serialization
add_executable(server_requests
    server.cpp
)
target_include_directories(server_requests PRIVATE ${CMAKE_SOURCE_DIR}/serialization)

add_executable(client_requests
    client.cpp
)
target_include_directories(client_requests PRIVATE ${CMAKE_SOURCE_DIR}/serialization)

if (WIN32)
    target_link_libraries(server_requests PRIVATE ws2_32)
    target_link_libraries(client_requests PRIVATE ws2_32)
endif()
