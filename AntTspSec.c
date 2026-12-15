/* ---------------------------------------------------------------
Práctica 2.
Código fuente: AntTspSec.zip
Grau Informàtica
XXXXXXXXX Diogo Filipe Alves Pires.
NIF i Nombre completo autor2.
--------------------------------------------------------------- */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

#include "Ant.h"

typedef struct    //-> Estructura trabajo hilo
{
    int HormigaIni, HormigaFin;
    int FilaIni, FilaFin;
} TInfoHilo, *PtrInfoHilo;

typedef struct   //-> Barrera
{
    pthread_mutex_t Mutex;
    pthread_cond_t Cond;
    int Total, Llegados;
    unsigned long Generacion;
} TBarrera;

int NThreads=1;
pthread_t *Hilos;
PtrInfoHilo InfoHilos;
TAnt MejorHormiga;
pthread_mutex_t MutexMejor = PTHREAD_MUTEX_INITIALIZER;     // Mutex
pthread_mutex_t MutexControl = PTHREAD_MUTEX_INITIALIZER;   // Mutex
pthread_cond_t CondInicio = PTHREAD_COND_INITIALIZER;       // Variable de condición
pthread_cond_t CondFin = PTHREAD_COND_INITIALIZER;          // Variable de condición
int IteracionActual=0, HilosPendientes=0, FinTrabajo=0;
TBarrera Barrera;

// Prototipos Funciones:
void ComprobarError(int err, char *mensaje);
void DesbloquearMutex(void *mutex);
void BarreraInicializar(TBarrera *b, int total);
void BarreraEsperar(TBarrera *b);
void RepartirTrabajo(void);
void CrearHilos(void);
void EjecutarIteracion(int iteracion);
void FinalizarHilos(void);
void *Trabajador(void *arg);

int main(int argc, char **argv)
{
    char *CiudadesFileName=NULL, *SolucionFileName=NULL;
    int NIteraciones=DN_ITERACIONES;
    int par;
    double mejor_anterior;
    struct timespec inicio, fin;

    // Procesar argumentos
    if (argc > 11) {
        fprintf(stderr, "Uso: AntTspSec [-c <fic_ciudades>] [-s <fichero_sol>] [-h <num_hormigas>] [-i <num_iteraciones>] [-t <num_hilos>]\n");
        return 1;
    }

    // Procesar parámetros opcionales
    for(par=1; par<argc && argv[par][0]=='-'; par++)
    {
        if (argv[par][0]=='-')
        {
            switch(argv[par][1])
            {
                case 'c':
                    CiudadesFileName = argv[++par];
                    break;

                case 's':
                    SolucionFileName = argv[++par];
                    break;

                case 'h':
                    NHormigas = atoi(argv[++par]);
                    break;

                case 'i':
                    NIteraciones = atoi(argv[++par]);
                    break;

                case 't':
                    NThreads = atoi(argv[++par]);
                    break;

                default:
                    fprintf(stderr, "Error, el parametro opcional %d es incorrecto (%s).\n", par, argv[par]);
                    return 2;
            }
        }
    }

    if (NThreads < 1) {
        fprintf(stderr, "Error, el numero de hilos debe ser mayor que 0.\n");
        return 2;
    }

    //srand(time(NULL));
    srand(5);

    if (CiudadesFileName==NULL)
        Inicializar_Ciudades_Random();
    else
        Inicializar_Ciudades_Fichero(CiudadesFileName);

    // Reservar memoria hormigas
    Hormigas = malloc(sizeof(TAnt)*NHormigas);
    if (Hormigas==NULL)  {
        fprintf(stderr,"[Main] Error reserva memoria vector hormigas.\n");
        exit(5);
    }

    //double inicio = clock();
    clock_gettime(CLOCK_MONOTONIC, &inicio);

    MejorHormiga.Longitud = 1e30;

    // Creación de hilos
    RepartirTrabajo();
    BarreraInicializar(&Barrera, NThreads);
    CrearHilos();

    /* Bucle principal del algoritmo. Que ejecuta N Iteraciones. */
    for(Iteracion=1; Iteracion<=NIteraciones; Iteracion++)
    {
        mejor_anterior = MejorHormiga.Longitud;

        EjecutarIteracion(Iteracion);

        if(MejorHormiga.Longitud < mejor_anterior) {
            printf("\nIter %d Mejor -> ",Iteracion);
            MostrarHormiga(&MejorHormiga);
            printf("\n");
        }

        if(Iteracion % 100 == 0 || Iteracion == 1) {
            printf("\rIter %d Mejor Camino ==>  %.1f.                                                                                   ",Iteracion, MejorHormiga.Longitud);
            //MostrarHormiga(&MejorHormiga);
        }
    }

    // Finalización de hilos
    FinalizarHilos();

    // Mostramos mejor solución por pantalla.
    //double t = (double)(clock() - inicio) / CLOCKS_PER_SEC;
    clock_gettime(CLOCK_MONOTONIC, &fin);
    double tiempo_total = (fin.tv_sec - inicio.tv_sec) +
                          (fin.tv_nsec - inicio.tv_nsec) / 1e9;
    printf("\n[TSP] Tiempo requerido solventar TSP con %d ciudades: %05.6f secs con %d hormigas, %d Threads y %d iteraciones.\n", NCiudades, tiempo_total, NHormigas, NThreads, Iteracion-1);
    printf("      Mejor solución encontrada con longitud %.1f:",MejorHormiga.Longitud);
    MostrarHormiga(&MejorHormiga);
    printf("\n");

    // Escritura solución en fichero salida.
    if (SolucionFileName!=NULL)
    {
        FILE *f = fopen(SolucionFileName, "w");
        if (f==NULL) {
            fprintf(stderr, "Error abrir fichero solución %s.\n",SolucionFileName);
            return 2;
        }
        fprintf(f,"\n[TSP] Tiempo requerido solventar TSP con %d ciudades: %05.6f secs con %d hormigas, %d Threads y %d iteraciones.\n", NCiudades, tiempo_total, NHormigas, NThreads, Iteracion-1);
        fprintf(f,"      Mejor solución encontrada con longitud %.1f:",MejorHormiga.Longitud);
        MostrarHormigaFichero(&MejorHormiga, f);
    }

    return 0;
}

void ComprobarError(int err, char *mensaje)
{
    if (err != 0) {
        fprintf(stderr, "%s: %s.\n", mensaje, strerror(err));
        exit(6);
    }
}

void DesbloquearMutex(void *mutex)
{
    pthread_mutex_unlock((pthread_mutex_t *) mutex);
}

void BarreraInicializar(TBarrera *b, int total)
{
    ComprobarError(pthread_mutex_init(&b->Mutex, NULL), "[Barrera] Error en pthread_mutex_init");
    ComprobarError(pthread_cond_init(&b->Cond, NULL), "[Barrera] Error en pthread_cond_init");
    b->Total = total;
    b->Llegados = 0;
    b->Generacion = 0;
}

void BarreraEsperar(TBarrera *b)
{
    unsigned long mi_generacion;

    // Mutex
    ComprobarError(pthread_mutex_lock(&b->Mutex), "[Barrera] Error en pthread_mutex_lock");
    pthread_cleanup_push(DesbloquearMutex, &b->Mutex);

    mi_generacion = b->Generacion;
    b->Llegados++;
    if (b->Llegados == b->Total)
    {
        b->Llegados = 0;
        b->Generacion++;
        // Variable de condición
        ComprobarError(pthread_cond_broadcast(&b->Cond), "[Barrera] Error en pthread_cond_broadcast");
    }
    else
    {
        // Variable de condición
        while (mi_generacion == b->Generacion)
            ComprobarError(pthread_cond_wait(&b->Cond, &b->Mutex), "[Barrera] Error en pthread_cond_wait");
    }

    pthread_cleanup_pop(1);
}

void RepartirTrabajo(void)
{
    int base_h = NHormigas / NThreads, resto_h = NHormigas % NThreads;
    int base_f = NCiudades / NThreads, resto_f = NCiudades % NThreads;

    Hilos = malloc(sizeof(pthread_t)*NThreads);
    InfoHilos = malloc(sizeof(TInfoHilo)*NThreads);
    if (Hilos==NULL || InfoHilos==NULL) {
        fprintf(stderr,"[Main] Error reserva memoria hilos.\n");
        exit(5);
    }

    for (int t=0; t<NThreads; t++)
    {
        InfoHilos[t].HormigaIni = t*base_h + (t < resto_h ? t : resto_h);
        InfoHilos[t].HormigaFin = InfoHilos[t].HormigaIni + base_h + (t < resto_h ? 1 : 0);
        InfoHilos[t].FilaIni = t*base_f + (t < resto_f ? t : resto_f);
        InfoHilos[t].FilaFin = InfoHilos[t].FilaIni + base_f + (t < resto_f ? 1 : 0);
    }
}

void CrearHilos(void)
{
    int err;

    for (int t=0; t<NThreads; t++)
    {
        // Creación de hilo
        if ((err = pthread_create(&Hilos[t], NULL, Trabajador, &InfoHilos[t])) != 0)
        {
            fprintf(stderr, "[Main] Error creando el hilo %d: %s.\n", t, strerror(err));
            // Finalización de hilos
            for (int c=0; c<t; c++)
                pthread_cancel(Hilos[c]);
            for (int c=0; c<t; c++)
                pthread_join(Hilos[c], NULL);
            exit(6);
        }
    }
}

void EjecutarIteracion(int iteracion)
{
    // Mutex
    ComprobarError(pthread_mutex_lock(&MutexControl), "[Main] Error en pthread_mutex_lock");

    IteracionActual = iteracion;
    HilosPendientes = NThreads;
    // Variable de condición
    ComprobarError(pthread_cond_broadcast(&CondInicio), "[Main] Error en pthread_cond_broadcast");

    // Variable de condición
    while (HilosPendientes > 0)
        ComprobarError(pthread_cond_wait(&CondFin, &MutexControl), "[Main] Error en pthread_cond_wait");

    // Mutex
    ComprobarError(pthread_mutex_unlock(&MutexControl), "[Main] Error en pthread_mutex_unlock");
}

void FinalizarHilos(void)
{
    // Mutex
    ComprobarError(pthread_mutex_lock(&MutexControl), "[Main] Error en pthread_mutex_lock");
    FinTrabajo = 1;
    // Variable de condición
    ComprobarError(pthread_cond_broadcast(&CondInicio), "[Main] Error en pthread_cond_broadcast");
    // Mutex
    ComprobarError(pthread_mutex_unlock(&MutexControl), "[Main] Error en pthread_mutex_unlock");

    // Finalización de hilos
    for (int t=0; t<NThreads; t++)
        ComprobarError(pthread_join(Hilos[t], NULL), "[Main] Error en pthread_join");
}

void *Trabajador(void *arg)
{
    PtrInfoHilo info = (PtrInfoHilo) arg;
    int iteracion = 0, mejor_local;

    while (1)
    {
        // Mutex
        ComprobarError(pthread_mutex_lock(&MutexControl), "[Hilo] Error en pthread_mutex_lock");
        pthread_cleanup_push(DesbloquearMutex, &MutexControl);
        // Variable de condición
        while (!FinTrabajo && IteracionActual == iteracion)
            ComprobarError(pthread_cond_wait(&CondInicio, &MutexControl), "[Hilo] Error en pthread_cond_wait");
        iteracion = FinTrabajo ? 0 : IteracionActual;
        pthread_cleanup_pop(1);

        if (iteracion == 0)
            break;

        // Se procesan todas las hormigas en cada iteración
        mejor_local = -1;
        for(int k=info->HormigaIni; k<info->HormigaFin; k++)
        {
            // Inicializar Hormigas
            memset(&(Hormigas[k]),0,sizeof(TAnt));

            // Se genera la solución de la hormiga
            CrearSolucion(&(Hormigas[k]));

            if (mejor_local < 0 || Hormigas[k].Longitud < Hormigas[mejor_local].Longitud)
                mejor_local = k;
        }

        // Se actualiza la mejor solución.
        if (mejor_local >= 0)
        {
            // Mutex
            ComprobarError(pthread_mutex_lock(&MutexMejor), "[Hilo] Error en pthread_mutex_lock");
            if (Hormigas[mejor_local].Longitud < MejorHormiga.Longitud)
                memcpy(&MejorHormiga, &(Hormigas[mejor_local]), sizeof(TAnt));
            // Mutex
            ComprobarError(pthread_mutex_unlock(&MutexMejor), "[Hilo] Error en pthread_mutex_unlock");
        }

        BarreraEsperar(&Barrera);

        // Se evaporan las feromonas.
        EvaporarFeromonas(info->FilaIni, info->FilaFin);

        // Se depositan nuevas feromonas asociadas con los nuevos caminos/soluciones.
        DepositarFeromonas(info->FilaIni, info->FilaFin);

        // Mutex
        ComprobarError(pthread_mutex_lock(&MutexControl), "[Hilo] Error en pthread_mutex_lock");
        HilosPendientes--;
        // Variable de condición
        if (HilosPendientes == 0)
            ComprobarError(pthread_cond_signal(&CondFin), "[Hilo] Error en pthread_cond_signal");
        // Mutex
        ComprobarError(pthread_mutex_unlock(&MutexControl), "[Hilo] Error en pthread_mutex_unlock");
    }

    return NULL;
}
