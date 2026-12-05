
//
// Mundo.cpp: implementation of the CMundo class.
//
//////////////////////////////////////////////////////////////////////

#include <fstream>
#include "MundoServidor.h"
#include<new>
//#include "glut.h"

#include <GL/freeglut.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

// Bibliotecas para trabajar con la FIFO
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <cerrno>
// Bibliotecas para proyeccion en memoria
#include <sys/mman.h>
#include <cstdio>
//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CMundo::CMundo()
{
    fd = -1;
    //fdEstado = -1;
    fdComandos = -1;
    modalidad = 2;
    pDatos = nullptr;
    // Variables compartidas entre hilos
    teclaRecibida = 0;
    comandoPendiente = false;
    terminarHilo = false;
    hiloCreado = false;
    // Inicializar el mutex
    pthread_mutex_init(&mutexComandos, nullptr);
    //Init();
    // PRACTICA 5: Version multicliente
    hiloConexionCreado = false;

    pthread_mutex_init(&mutexClientes, nullptr);
}

CMundo::~CMundo()
{
    // Solicitar la finalizacion de los hilos
    pthread_mutex_lock(&mutexComandos);
    terminarHilo = true;
    pthread_mutex_unlock(&mutexComandos);

    // Desbloquear el hilo de conexiones
    socketConexion.Shutdown();

    // Esperar al hilo de conexiones
    if (hiloConexionCreado)
    {
        pthread_join(hiloConexion, nullptr);
    }

    // Desbloquear los hilos receptores
    for (size_t i = 0; i < clientes.size(); i++)
    {
        clientes[i]->socket.Shutdown();
    }

    // Esperar a que terminen los hilos
    for (size_t i = 0; i < clientes.size(); i++)
    {
        if (clientes[i]->hiloCreado)
        {
            pthread_join(clientes[i]->hilo, nullptr);
        }
    }

    // Cerrar sockets y liberar memoria
    for (size_t i = 0; i < clientes.size(); i++)
    {
        clientes[i]->socket.Close();
        delete clientes[i];
    }

    clientes.clear();

    // Cerrar socket de conexiones
    socketConexion.Close();

    // Liberar los mutex
    pthread_mutex_destroy(&mutexClientes);
    pthread_mutex_destroy(&mutexComandos);

    // Cerrar FIFO del logger
    if (fd >= 0)
    {
        close(fd);
    }

    // Liberar memoria compartida
    if (pDatos != nullptr)
    {
        pDatos->finPartida = 1;

        pDatos->~DatosMemCompartida();

        munmap(pDatos, sizeof(DatosMemCompartida));
    }
}


void* CMundo::hilo_conexiones(void* argumento)
{
    CMundo* mundo = static_cast<CMundo*>(argumento);

    mundo->AceptaClientes();

    return nullptr;
}

void* CMundo::hilo_cliente(void* argumento)
{
    DatosCliente* cliente =
        static_cast<DatosCliente*>(argumento);

    cliente->mundo->RecibeComandosCliente(cliente);

    return nullptr;
}


void CMundo::AceptaClientes()
{
    printf("Hilo de conexiones iniciado.\n");

   int numeroClientes = modalidad;

   for (int i = 0; i < numeroClientes; i++)
    {

    	// Comprobar si debemos finalizar
	pthread_mutex_lock(&mutexComandos);
	bool terminar = terminarHilo;
	pthread_mutex_unlock(&mutexComandos);

	if (terminar)
	{
    	break;
	}
        DatosCliente* cliente = new DatosCliente{};

        cliente->mundo = this;
        if (modalidad == 1)
	{
    	cliente->numeroJugador = 2;
	}
	else
	{
  	  cliente->numeroJugador = i + 1;
	}
       
        cliente->teclaRecibida = 0;
        cliente->comandoPendiente = false;
        cliente->conectado = false;
        cliente->hiloCreado = false;
	cliente->desconectado = false;
        printf("Esperando al jugador %d...\n",
               cliente->numeroJugador);

        cliente->socket = socketConexion.Accept();
        if (!cliente->socket.IsValid())
	{
    		delete cliente;
    		break;
	}

        // Incorporar el cliente al vector
        pthread_mutex_lock(&mutexClientes);

        clientes.push_back(cliente);

        int resultado = pthread_create(
            &cliente->hilo,
            nullptr,
            CMundo::hilo_cliente,
            cliente
        );

        if (resultado == 0)
        {
            cliente->hiloCreado = true;
        }
        else
        {
            printf("Error al crear el hilo del cliente\n");
            cliente->desconectado = true;
            cliente->socket.Close();
        }

        pthread_mutex_unlock(&mutexClientes);
    }

    printf("Hilo de conexiones finalizado.\n");
}


void CMundo::RecibeComandosCliente(DatosCliente* cliente)
{
    // Recibir el nombre del cliente
    int total = 0;

    while (total < sizeof(cliente->nombre))
    {
        int recibidos = cliente->socket.Receive(
            cliente->nombre + total,
            sizeof(cliente->nombre) - total
        );

       if (recibidos <= 0)
{
    printf("Error al recibir el nombre\n");

    pthread_mutex_lock(&mutexClientes);
    cliente->desconectado = true;
    pthread_mutex_unlock(&mutexClientes);

    return;
}
        total += recibidos;
    }

    cliente->nombre[31] = '\0';

    printf("Jugador %d conectado: %s\n",
           cliente->numeroJugador,
           cliente->nombre);

    pthread_mutex_lock(&mutexClientes);

cliente->conectado = true;
cliente->desconectado = false;

pthread_mutex_unlock(&mutexClientes);
    char tecla;

    while (true)
    {
        pthread_mutex_lock(&mutexComandos);
        bool terminar = terminarHilo;
        pthread_mutex_unlock(&mutexComandos);

        if (terminar)
            break;

        int recibidos = cliente->socket.Receive(&tecla, 1);

        if (recibidos <= 0)
            break;

        pthread_mutex_lock(&mutexComandos);

        cliente->teclaRecibida = tecla;
        cliente->comandoPendiente = true;

        pthread_mutex_unlock(&mutexComandos);
    }

  pthread_mutex_lock(&mutexClientes);

cliente->conectado = false;
cliente->desconectado = true;

pthread_mutex_unlock(&mutexClientes);

    printf("Hilo del jugador %d finalizado.\n",
           cliente->numeroJugador);
}


void* CMundo::hilo_comandos(void* argumento)
{
    // Recuperamos el objeto CMundo que recibimos
    CMundo* mundo = static_cast<CMundo*>(argumento);

    // Ejecutamos la funcion receptora
    mundo->RecibeComandosJugador();

    return nullptr;
}

void CMundo::RecibeComandosJugador()
{
    printf("Hilo de comandos TCP iniciado.\n");

    char tecla;

    while (true)
    {
        // Consultar si debemos finalizar
        pthread_mutex_lock(&mutexComandos);
        bool terminar = terminarHilo;
        pthread_mutex_unlock(&mutexComandos);

        if (terminar)
            break;

        // Comprobar si hay datos disponibles
        if (socketCliente.DatosDisponibles())
        {
            int recibidos = socketCliente.Receive(&tecla, 1);

            if (recibidos == 1)
            {
                pthread_mutex_lock(&mutexComandos);

                teclaRecibida = tecla;
                comandoPendiente = true;

                pthread_mutex_unlock(&mutexComandos);
            }
            else
            {
                printf("Cliente desconectado.\n");
                break;
            }
        }

        // Evitar consumir CPU innecesariamente
        usleep(10000);
    }

    printf("Hilo de comandos finalizado.\n");
}


void CMundo::InitGL()
{
    // Habilitamos las luces, la renderizacion
    // y el color de los materiales
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHTING);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_COLOR_MATERIAL);

    glMatrixMode(GL_PROJECTION);
    gluPerspective(40.0, 800/600.0f, 0.1, 150);
}

void print(char *mensaje, int x, int y, float r, float g, float b)
{
    glDisable(GL_LIGHTING);

    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();

    gluOrtho2D(0, glutGet(GLUT_WINDOW_WIDTH),
               0, glutGet(GLUT_WINDOW_HEIGHT));

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glColor3f(r, g, b);

    glRasterPos3f(
        x,
        glutGet(GLUT_WINDOW_HEIGHT)-18-y,
        0
    );

    int len = strlen(mensaje);

    for (int i = 0; i < len; i++)
        glutBitmapCharacter(
            GLUT_BITMAP_HELVETICA_18,
            mensaje[i]
        );

    glMatrixMode(GL_TEXTURE);
    glPopMatrix();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    glEnable(GL_DEPTH_TEST);
}

void CMundo::OnDraw()
{
    // Borrado de la pantalla
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Definimos el punto de vista
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    gluLookAt(
        0.0, 0, 17,
        0.0, 0.0, 0.0,
        0.0, 1.0, 0.0
    );

    // Dibujamos las puntuaciones
    char cad[100];

    sprintf(cad, "Jugador1: %d", puntos1);
    print(cad, 10, 0, 1, 1, 1);

    sprintf(cad, "Jugador2: %d", puntos2);
    print(cad, 650, 0, 1, 1, 1);

    // Dibujamos las paredes
    for (int i = 0; i < paredes.size(); i++)
    {
        paredes[i].Dibuja();
    }

    fondo_izq.Dibuja();
    fondo_dcho.Dibuja();

    jugador1.Dibuja();
    jugador2.Dibuja();

    esfera.Dibuja();

    // Cambiar el buffer
    glutSwapBuffers();
}

void CMundo::OnTimer(int value)
{
    // Indica si la partida ha terminado
    bool finPartida = false;

// PRACTICA 5: Gestionar jugadores conectados

// PRACTICA 5: Gestionar jugadores conectados
static bool partidaIniciada = false;

int jugadoresConectados = 0;
bool jugadorDesconectado = false;

pthread_mutex_lock(&mutexClientes);

for (size_t i = 0; i < clientes.size(); i++)
{
    if (clientes[i]->conectado)
    {
        jugadoresConectados++;
    }

    if (clientes[i]->desconectado)
    {
        jugadorDesconectado = true;
    }
}

pthread_mutex_unlock(&mutexClientes);

// Finalizar si un jugador se desconecta
if (jugadorDesconectado || (partidaIniciada && jugadoresConectados < modalidad))
{
    printf("Un jugador se ha desconectado.\n");

    if (pDatos != nullptr)
    {
        pDatos->finPartida = 1;
    }

    glutLeaveMainLoop();
    return;
}

// Esperar a los dos jugadores
if (jugadoresConectados < modalidad)
{
    return;
}

// Iniciar la partida
if (!partidaIniciada)
{
    partidaIniciada = true;

    printf("Todos los clientes necesarios estan conectados.\n");
    printf("Comienza la partida.\n");
}


    // ==========================================
    // PRACTICA 4: PROCESAR COMANDOS DEL CLIENTE
    // ==========================================
/*
    unsigned char tecla = 0;
    bool hayComando = false;

    // Leer el comando de forma segura
    pthread_mutex_lock(&mutexComandos);

    if (comandoPendiente)
    {
        tecla = teclaRecibida;
        hayComando = true;
        comandoPendiente = false;
    }

    pthread_mutex_unlock(&mutexComandos);

    // Aplicar el comando desde el hilo principal
    if (hayComando)
    {
        OnKeyboardDown(tecla, 0, 0);
    }*/


// PRACTICA 5: Procesar comandos de los clientes

pthread_mutex_lock(&mutexClientes);
pthread_mutex_lock(&mutexComandos);

for (size_t i = 0; i < clientes.size(); i++)
{
    DatosCliente* cliente = clientes[i];

    if (cliente->conectado && cliente->comandoPendiente)
    {
        unsigned char tecla = cliente->teclaRecibida;

        cliente->comandoPendiente = false;

        // Jugador 1: raqueta izquierda
        if (cliente->numeroJugador == 1)
        {
            if (tecla == 'w')
                jugador1.velocidad.y = 4;

            if (tecla == 's')
                jugador1.velocidad.y = -4;
        }

        // Jugador 2: raqueta derecha
        if (cliente->numeroJugador == 2)
        {
            if (tecla == 'o')
                jugador2.velocidad.y = 4;

            if (tecla == 'l')
                jugador2.velocidad.y = -4;
        }
    }
}

pthread_mutex_unlock(&mutexComandos);
pthread_mutex_unlock(&mutexClientes);

// Control del bot en modalidad 1
if (modalidad == 1 && pDatos != nullptr)
{
    if (pDatos->accion == 1)
    {
        OnKeyboardDown('w', 0, 0);
    }
    else if (pDatos->accion == -1)
    {
        OnKeyboardDown('s', 0, 0);
    }
    else
    {
        jugador1.velocidad.y = 0;
    }
}

    // Movimiento de los jugadores y la pelota
    jugador1.Mueve(0.025f);
    jugador2.Mueve(0.025f);
    esfera.Mueve(0.025f);

    // Rebotes con las paredes
    for (int i = 0; i < paredes.size(); i++)
    {
        paredes[i].Rebota(esfera);
        paredes[i].Rebota(jugador1);
        paredes[i].Rebota(jugador2);
    }

    // Rebotes con las raquetas
    jugador1.Rebota(esfera);
    jugador2.Rebota(esfera);

    // ====================================
    // PUNTO PARA EL JUGADOR 2
    // ====================================

    if (fondo_izq.Rebota(esfera))
    {
        esfera.centro.x = 0;
        esfera.centro.y = rand()/(float)RAND_MAX;

        esfera.velocidad.x =
            2 + 2*rand()/(float)RAND_MAX;

        esfera.velocidad.y =
            2 + 2*rand()/(float)RAND_MAX;

        puntos2++;

        // DEBUG: comprobar que detectamos el punto


        // Crear el mensaje para el logger
        char mensaje[128];

        snprintf(
            mensaje,
            sizeof(mensaje),
            "Jugador 2 marca 1 punto, lleva un total de %d puntos.\n",
            puntos2
        );

        // Enviar el mensaje por la FIFO
        if (fd >= 0)
        {
            ssize_t enviados = write(fd,mensaje,strlen(mensaje));

           /* if (puntos2 >= 3)
	{
	    printf("Fin de la partida. Gana el jugador 2.\n");
	    if (pDatos != nullptr)
	{
   	    pDatos->finPartida = 1;
	}
            glutLeaveMainLoop();
            return;
	}*/
	if (puntos2 >= 3)
	{
	    printf("Fin de la partida. Gana el jugador 2.\n");
	    finPartida = true;
	}
            if (enviados < 0)
            {
                perror("Error al escribir en la FIFO");
            }
        }
    }

    // ====================================
    // PUNTO PARA EL JUGADOR 1
    // ====================================

    if (fondo_dcho.Rebota(esfera))
    {
        esfera.centro.x = 0;
        esfera.centro.y = rand()/(float)RAND_MAX;

        esfera.velocidad.x =
            -2 - 2*rand()/(float)RAND_MAX;

        esfera.velocidad.y =
            -2 - 2*rand()/(float)RAND_MAX;

        puntos1++;

        // DEBUG: comprobar que detectamos el punto


        // Crear el mensaje para el logger
        char mensaje[128];

        snprintf(
            mensaje,
            sizeof(mensaje),
            "Jugador 1 marca 1 punto, lleva un total de %d puntos.\n",
            puntos1
        );

        // Enviar el mensaje por la FIFO
        if (fd >= 0)
        {
            ssize_t enviados = write(fd,mensaje,strlen(mensaje));
            /*if (puntos1 >= 3)
	{
	    printf("Fin de la partida. Gana el jugador 1.\n");
	    if (pDatos != nullptr)
	{
    	    pDatos->finPartida = 1;
	}
            glutLeaveMainLoop();
            return;
	}*/
	if (puntos1 >= 3)
	{
	    printf("Fin de la partida. Gana el jugador 1.\n");
	    finPartida = true;
	}

            if (enviados < 0)
            {
                perror("Error al escribir en la FIFO");
            }
        }
    }


    //CAMBIO DE PRACTCA 3
    if (pDatos != nullptr)
   {
     pDatos->esfera.centro = esfera.centro;

     pDatos->raqueta1.y1 = jugador1.y1;
     pDatos->raqueta1.y2 = jugador1.y2;
   }


    /*
    // ==========================================
    // PRACTICA 4: ENVIAR EL ESTADO AL CLIENTE
    // ==========================================

    // Si el cliente aun no esta conectado,
    // intentamos abrir nuevamente la FIFO.
    if (fdEstado == -1)
    {
        fdEstado = open("/tmp/tenis_estado",
                        O_WRONLY | O_NONBLOCK);
    }

    // Solo enviamos datos si hay conexion.
    if (fdEstado >= 0)
    {
        char mensajeEstado[256];

        // Preparar las posiciones y puntuaciones
        int longitud = snprintf(
            mensajeEstado,
            sizeof(mensajeEstado),
            "%f %f %f %f %f %f %f %f %f %f %d %d\n",
            esfera.centro.x,
            esfera.centro.y,
            jugador1.x1,
            jugador1.y1,
            jugador1.x2,
            jugador1.y2,
            jugador2.x1,
            jugador2.y1,
            jugador2.x2,
            jugador2.y2,
            puntos1,
            puntos2
        );

        // Enviar el mensaje por la FIFO
        if (longitud > 0 &&
            longitud < sizeof(mensajeEstado))
        {
            ssize_t enviados = write(
                fdEstado,
                mensajeEstado,
                longitud
            );

            // Si el cliente se desconecta,
            // cerramos para poder reconectar.
            if (enviados == -1)
            {
                if (errno == EPIPE)
                {
                    close(fdEstado);
                    fdEstado = -1;
                }
                else
                {
                    perror("Error al enviar estado");
                }
            }
        }
    }*/

// ==========================================
// PRACTICA 5: ENVIAR ESTADO MEDIANTE TCP
// ==========================================

   char mensajeEstado[256];

   // Preparar las posiciones y puntuaciones
   int longitud = snprintf(mensajeEstado,sizeof(mensajeEstado),"%f %f %f %f %f %f %f %f %f %f %d %d\n",esfera.centro.x,esfera.centro.y,jugador1.x1,jugador1.y1,jugador1.x2,jugador1.y2,jugador2.x1,jugador2.y1,jugador2.x2,jugador2.y2,puntos1,puntos2);


// PRACTICA 5: Enviar estado a todos los clientes
if (longitud > 0 &&
    longitud < sizeof(mensajeEstado))
{
    std::vector<DatosCliente*> destinos;

    pthread_mutex_lock(&mutexClientes);

    for (size_t i = 0; i < clientes.size(); i++)
    {
        if (clientes[i]->conectado)
        {
            destinos.push_back(clientes[i]);
        }
    }

    pthread_mutex_unlock(&mutexClientes);

    for (size_t i = 0; i < destinos.size(); i++)
    {
        DatosCliente* cliente = destinos[i];

        if (cliente->socket.Send(mensajeEstado, longitud) == -1)
        {
            printf("Error al enviar estado al jugador %d\n",
                   cliente->numeroJugador);

            finPartida = true;
        }
    }
}


       // ==========================================
    // FINALIZAR PARTIDA
    // ==========================================

    if (finPartida)
    {
        // Avisar al bot mediante memoria compartida
        if (pDatos != nullptr)
        {
            pDatos->finPartida = 1;
        }

        // Cerrar el bucle grafico del servidor
        glutLeaveMainLoop();
    }

}

void CMundo::OnKeyboardDown(unsigned char key, int x, int y)
{
    switch (key)
    {
        case 's':
            jugador1.velocidad.y = -4;
            break;

        case 'w':
            jugador1.velocidad.y = 4;
            break;

        case 'l':
            jugador2.velocidad.y = -4;
            break;

        case 'o':
            jugador2.velocidad.y = 4;
            break;
    }
}

void CMundo::Init()
{

printf("\n");
printf("================================\n");
printf("       TENIS - PRACTICA 5\n");
printf("================================\n");
printf("1. Jugador contra BOT\n");
printf("2. Jugador contra jugador\n");

do
{
    printf("Selecciona modalidad (1 o 2): ");

    if (scanf("%d", &modalidad) != 1)
    {
        modalidad = 0;

        int c;
        while ((c = getchar()) != '\n' && c != EOF)
        {
        }

        if (c == EOF)
        {
            modalidad = 2;
            break;
        }
    }

} while (modalidad != 1 && modalidad != 2);

    /*
    // Crear la FIFO para enviar el estado al cliente
    if (mkfifo("/tmp/tenis_estado", 0666) == -1)
    {
        if (errno != EEXIST)
        {
            perror("Error al crear la FIFO de estado");
        }
    }

    // Abrir la FIFO en modo escritura sin bloquear
    fdEstado = open("/tmp/tenis_estado", O_WRONLY | O_NONBLOCK);

    if (fdEstado == -1)
    {
        // Si aun no hay cliente conectado, lo intentaremos despues
        if (errno != ENXIO)
        {
            perror("Error al abrir la FIFO de estado");
        }
    }*/

    Plano p;

    // Pared inferior
    p.x1 = -7;
    p.y1 = -5;
    p.x2 = 7;
    p.y2 = -5;
    paredes.push_back(p);

    // Pared superior
    p.x1 = -7;
    p.y1 = 5;
    p.x2 = 7;
    p.y2 = 5;
    paredes.push_back(p);

    // Fondo izquierdo
    fondo_izq.r = 0;
    fondo_izq.x1 = -7;
    fondo_izq.y1 = -5;
    fondo_izq.x2 = -7;
    fondo_izq.y2 = 5;

    // Fondo derecho
    fondo_dcho.r = 0;
    fondo_dcho.x1 = 7;
    fondo_dcho.y1 = -5;
    fondo_dcho.x2 = 7;
    fondo_dcho.y2 = 5;

    // Jugador izquierdo
    jugador1.g = 0;
    jugador1.x1 = -6;
    jugador1.y1 = -1;
    jugador1.x2 = -6;
    jugador1.y2 = 1;

    // Jugador derecho
    jugador2.g = 0;
    jugador2.x1 = 6;
    jugador2.y1 = -1;
    jugador2.x2 = 6;
    jugador2.y2 = 1;

    // Inicializar puntuaciones
    puntos1 = 0;
    puntos2 = 0;

    // ====================================
    // CONEXION CON EL LOGGER
    // ====================================



    fd = open("/tmp/tenis_fifo", O_WRONLY);

    if (fd < 0)
    {
        perror("Error al abrir la FIFO");
    }

    // --------------------------------------
    // CODIGO PROYECCION EN MEMORIA
    // --------------------------------------
    int fdMem = open("/tmp/tenis_mem", O_RDWR | O_CREAT, 0666);

    if (fdMem == -1)
    {
    	perror("Error al abrir el fichero compartido");
    	return;
    }

    if (ftruncate(fdMem, sizeof(DatosMemCompartida)) == -1)
    {
    	perror("Error al establecer el tamaño del fichero");
    	close(fdMem);
    	return;
    }

    void* direccion = mmap(nullptr,sizeof(DatosMemCompartida),PROT_READ | PROT_WRITE,MAP_SHARED,fdMem,0);

    if (direccion == MAP_FAILED)
    {
    	perror("Error al proyectar la memoria");
    	close(fdMem);
    	return;
    }

    close(fdMem);

    pDatos = new(direccion) DatosMemCompartida;
    pDatos->accion = 0;
    pDatos->finPartida = 0;
    pDatos->esfera.centro = esfera.centro;
    pDatos->raqueta1.y1 = jugador1.y1;
    pDatos->raqueta1.y2 = jugador1.y2;
    // PRACTICA 4: crear el hilo receptor de comandos
    /*if (pthread_create(&thid1, nullptr, CMundo::hilo_comandos, this) != 0)
   {
        perror("Error al crear el hilo de comandos");
   }*/

// ==========================================
// PRACTICA 5: CONEXION MEDIANTE SOCKETS
// ==========================================

/*
char ip[] = "127.0.0.1";
int puerto = 5000;

if (socketConexion.InitServer(ip, puerto) == -1)
{
    printf("Error al inicializar el servidor\n");
    return;
}

printf("Servidor esperando conexion...\n");

socketCliente = socketConexion.Accept();

printf("Conexion aceptada por el servidor\n");

// PRACTICA 5: Recibir nombre del cliente
char nombre[32] = {0};
int total = 0;

while (total < sizeof(nombre))
{
    int recibidos = socketCliente.Receive(
        nombre + total,
        sizeof(nombre) - total
    );

    if (recibidos <= 0)
    {
        printf("Error al recibir el nombre\n");
        return;
    }

    total += recibidos;
}

nombre[31] = '\0';

printf("Cliente conectado: %s\n", nombre);


   int resultado = pthread_create(
    &thid1,
    nullptr,
    CMundo::hilo_comandos,
    this
);

    if (resultado == 0)
   {
    hiloCreado = true;
   }
   else
   {
    fprintf(stderr, "Error al crear el hilo: %d\n", resultado);
  }*/


// ========================================
// PRACTICA 5: VERSION MULTICLIENTE
// ========================================

char ip[] = "127.0.0.1";
int puerto = 5000;

if (socketConexion.InitServer(ip, puerto) == -1)
{
    printf("Error al inicializar el servidor\n");
    return;
}

printf("Servidor preparado para recibir clientes...\n");

// Crear el hilo de aceptacion de conexiones
int resultado = pthread_create(&hiloConexion,nullptr,CMundo::hilo_conexiones,this);

if (resultado == 0)
{
    hiloConexionCreado = true;
}
else
{
    fprintf(stderr,
            "Error al crear el hilo de conexiones: %d\n",
            resultado);
}

}
