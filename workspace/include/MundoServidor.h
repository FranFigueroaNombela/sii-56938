// Mundo.h: interface for the CMundo class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_MUNDO_H__9510340A_3D75_485F_93DC_302A43B8039A__INCLUDED_)
#define AFX_MUNDO_H__9510340A_3D75_485F_93DC_302A43B8039A__INCLUDED_

#include <vector>
#include "Plano.h"
#include "DatosMemCompartida.h"

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "Esfera.h"
#include "Raqueta.h"
#include "Socket.h"
#include <pthread.h>

// Declaracion adelantada de CMundo
class CMundo;

// PRACTICA 5: Datos de cada cliente conectado
struct DatosCliente
{
    CMundo* mundo;
    Socket socket;
    pthread_t hilo;

    int numeroJugador;
    char nombre[32];

    unsigned char teclaRecibida;
    bool comandoPendiente;
    bool conectado;
    bool hiloCreado;
    bool desconectado;
};

class CMundo
{
public:
	void Init();
	CMundo();
	virtual ~CMundo();

	void InitGL();
	void OnKeyboardDown(unsigned char key, int x, int y);
	void OnTimer(int value);
	void OnDraw();
	// PRACTICA 4: recepcion de comandos del cliente
	static void* hilo_comandos(void* argumento);
	void RecibeComandosJugador();

	// PRACTICA 5: Version multicliente
	static void* hilo_conexiones(void* argumento);
	void AceptaClientes();

	static void* hilo_cliente(void* argumento);
	void RecibeComandosCliente(DatosCliente* cliente);

	Esfera esfera;
	std::vector<Plano> paredes;
	Plano fondo_izq;
	Plano fondo_dcho;
	Raqueta jugador1;
	Raqueta jugador2;
	DatosMemCompartida* pDatos;
        int puntos1;
   	int puntos2;

    	// FIFO de la practica 2: comunicacion con logger
    	int fd;

    	// FIFO de la practica 4: enviar el estado al cliente
    	//int fdEstado;

    	// FIFO de la practica 4: recibir comandos del cliente
    	int fdComandos;
    	// PRACTICA 5: Comunicacion mediante sockets
	Socket socketConexion;
	Socket socketCliente;

	// PRACTICA 5: Version multicliente
	std::vector<DatosCliente*> clientes;

	pthread_t hiloConexion;
	bool hiloConexionCreado;

	pthread_mutex_t mutexClientes;
	
	// Modalidad de juego
	int modalidad;
    	// Identificador del hilo receptor
	pthread_t thid1;
	bool hiloCreado;
	// Protege los comandos compartidos entre hilos
	pthread_mutex_t mutexComandos;

	// Ultima tecla recibida
	unsigned char teclaRecibida;

	// Indica que hay un comando pendiente
	bool comandoPendiente;

	// Solicita la finalizacion del hilo
	bool terminarHilo;
};

#endif // !defined(AFX_MUNDO_H__9510340A_3D75_485F_93DC_302A43B8039A__INCLUDED_)
