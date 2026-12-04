
CMAKE_MINIMUM_REQUIRED(VERSION 3.10)
PROJECT(TENIS)

INCLUDE_DIRECTORIES(${PROJECT_SOURCE_DIR}/include)

# Archivos comunes al cliente y al servidor
SET(COMMON_SRCS
    src/Esfera.cpp
    src/Plano.cpp
    src/Raqueta.cpp
    src/Vector2D.cpp
    src/Socket.cpp
)

# Programa servidor
ADD_EXECUTABLE(servidor
    src/servidor.cpp
    src/MundoServidor.cpp
    ${COMMON_SRCS}
)

TARGET_LINK_LIBRARIES(servidor glut GL GLU pthread)
# Programa cliente
ADD_EXECUTABLE(cliente
    src/cliente.cpp
    src/MundoCliente.cpp
    ${COMMON_SRCS}
)

TARGET_LINK_LIBRARIES(cliente glut GL GLU)

# Programa logger de la practica 2
ADD_EXECUTABLE(logger src/logger.cpp)

# Programa bot de la practica 3
ADD_EXECUTABLE(bot src/bot.cpp)

