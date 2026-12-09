# Подпроект домашнего задания №4: текстовый чат
project(chat)

# Части 1-2: чат на потоках (сервер выводит сообщения, рассылает всем)
add_executable(chat_server
    chat_server.cpp
)

add_executable(chat_client
    chat_client.cpp
)

# Часть 3: тот же чат на опрашивании (поллинге)
add_executable(poll_chat_server
    poll_chat_server.cpp
)

add_executable(poll_chat_client
    poll_chat_client.cpp
)

if (WIN32)
    foreach(target chat_server chat_client poll_chat_server poll_chat_client)
        target_link_libraries(${target} PRIVATE ws2_32)
    endforeach()
    # Для _kbhit/_getch не нужно ничего дополнительно
endif()
