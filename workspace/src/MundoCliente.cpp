
//
// Mundo.cpp: implementation of the CMundo class.
//
//////////////////////////////////////////////////////////////////////

#include <fstream>
#include "MundoCliente.h"
#include<new>
//#include "glut.h"

#include <GL/freeglut.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <cstring>
#include <sys/stat.h>
#include <cerrno>
// Bibliotecas para trabajar con la FIFO
#include <fcntl.h>
#include <unistd.h>
// Bibliotecas para proyeccion en memoria
#include <sys/mman.h>
#include <cstdio>
//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CMundo::CMundo()
{
    fd = -1;
    fdEstado = -1;
    pDatos = nullptr;
    bytesEstado = 0;
    Init();
}

CMundo::~CMundo()
{
    // Cerrar la FIFO si se ha abierto correctamente
    if (fd >= 0)
    {
        close(fd);
    }
    
    // Cerrar la FIFO de comunicacion con el servidor
    if (fdEstado >= 0)
    {
        close(fdEstado);
    }
    // Cerrar la FIFO de comandos
    if (fdComandos >= 0)
    {
        close(fdComandos);
    }
    
    // Liberar memoria compartida
    if (pDatos != nullptr)
    {
        pDatos->~DatosMemCompartida();
    	munmap(pDatos, sizeof(DatosMemCompartida));
    }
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

// Si la FIFO no se pudo abrir al iniciar,
    // intentamos conectarnos de nuevo.
    if (fdEstado == -1)
    {
        fdEstado = open("/tmp/tenis_estado",
                        O_RDONLY | O_NONBLOCK);
    }

    // Si seguimos sin conexion, no podemos leer.
    if (fdEstado < 0)
    {
        return;
    }

    char datos[1024];

    // Leer los bytes disponibles sin bloquear.
    ssize_t recibidos = read(fdEstado, datos, sizeof(datos));

    if (recibidos < 0)
    {
        if (errno != EAGAIN && errno != EWOULDBLOCK)
        {
            perror("Error al leer estado");
            close(fdEstado);
            fdEstado = -1;
            fdComandos = -1;
            bytesEstado = 0;
        }
        return;
    }

    // Si no hay escritor conectado, read puede
    // devolver 0. Esperaremos nuevos datos.
    if (recibidos == 0)
    {
        return;
    }

    // Procesar los bytes recibidos uno a uno.
    for (ssize_t i = 0; i < recibidos; i++)
    {
        char caracter = datos[i];

        if (caracter == '\n')
        {
            // Hemos recibido una linea completa.
            bufferEstado[bytesEstado] = '\0';

            float pelotaX, pelotaY;
            float j1x1, j1y1, j1x2, j1y2;
            float j2x1, j2y1, j2x2, j2y2;
            int p1, p2;

            int valores = sscanf(
                bufferEstado,
                "%f %f %f %f %f %f %f %f %f %f %d %d",
                &pelotaX, &pelotaY,
                &j1x1, &j1y1, &j1x2, &j1y2,
                &j2x1, &j2y1, &j2x2, &j2y2,
                &p1, &p2
            );

            // Solo actualizar si tenemos los 12 valores.
            if (valores == 12)
            {
                esfera.centro.x = pelotaX;
                esfera.centro.y = pelotaY;

                jugador1.x1 = j1x1;
                jugador1.y1 = j1y1;
                jugador1.x2 = j1x2;
                jugador1.y2 = j1y2;

                jugador2.x1 = j2x1;
                jugador2.y1 = j2y1;
                jugador2.x2 = j2x2;
                jugador2.y2 = j2y2;

                puntos1 = p1;
                puntos2 = p2;
                // PRACTICA 4: finalizar el cliente
		// cuando alguno de los jugadores llegue a 3 puntos.

		if (puntos1 >= 3 || puntos2 >= 3)
		{
		    printf("Fin de la partida en el cliente.\n");
		    glutLeaveMainLoop();
		    return;
		}
            }

            // Preparar el buffer para la siguiente linea.
            bytesEstado = 0;
        }
        else
        {
            // Guardar el caracter si queda espacio.
            if (bytesEstado < (int)sizeof(bufferEstado) - 1)
            {
                bufferEstado[bytesEstado] = caracter;
                bytesEstado++;
            }
            else
            {
                // Evitar escribir fuera del buffer.
                bytesEstado = 0;
            }
        }
    }
    // PRACTICA 4:
    // El cliente ya no calcula los movimientos.
    // Recibira las posiciones desde el servidor.
    //CAMBIO DE PRACTICA 3
    /*if (pDatos != nullptr)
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

            if (puntos2 >= 3)
	{
	    printf("Fin de la partida. Gana el jugador 2.\n");
	    if (pDatos != nullptr)
	{
   	    pDatos->finPartida = 1;
	}
            glutLeaveMainLoop();
            return;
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
            if (puntos1 >= 3)
	{
	    printf("Fin de la partida. Gana el jugador 1.\n");
	    if (pDatos != nullptr)
	{
    	    pDatos->finPartida = 1;
	}
            glutLeaveMainLoop();
            return;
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
   */
    
}


void CMundo::OnKeyboardDown(unsigned char key, int x, int y)
{
    // Solo enviamos las teclas de control del juego
    if (key != 'w' && key != 's' && key != 'o' && key != 'l')
    {
        return;
    }

    // Si aun no estamos conectados, reintentamos
    if (fdComandos == -1)
    {
        fdComandos = open("/tmp/tenis_comandos",O_WRONLY | O_NONBLOCK);
    }

    // Enviar la tecla al servidor
    if (fdComandos >= 0)
    {
        ssize_t enviados = write(fdComandos, &key, 1);

        if (enviados == -1)
        {
            perror("Error al enviar comando");

            close(fdComandos);
            fdComandos = -1;
        }
    }
}


void CMundo::Init()
{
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

    // Conexion con el servidor
    fdEstado = open("/tmp/tenis_estado",
                    O_RDONLY | O_NONBLOCK);

    if (fdEstado == -1)
    {
        perror("Error al abrir la FIFO de estado");
    }
    
    // ==========================================
    // PRACTICA 4: FIFO DE COMANDOS
    // ==========================================

    // Crear la FIFO para enviar teclas al servidor
    if (mkfifo("/tmp/tenis_comandos", 0666) == -1)
    {
        if (errno != EEXIST)
        {
            perror("Error al crear la FIFO de comandos");
        }
    }

    // Abrir en escritura sin bloquear
    fdComandos = open("/tmp/tenis_comandos", O_WRONLY | O_NONBLOCK);

    if (fdComandos == -1 && errno != ENXIO)
    {
        perror("Error al abrir la FIFO de comandos");
    }


}
