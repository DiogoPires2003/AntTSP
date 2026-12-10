//
// Created by Fernando Cores Prado on 22/07/2026.
//

#include <stdlib.h>
#include <stdio.h>

#include "Tsp.h"

// Variables globales.
int NCiudades;  // Número ciudades del problema a resolver
double **MatrizDistancias, **MatrizFeromonas;    // Matriz de distancia y matriz de feromonas

void Inicializar_Ciudades_Fichero(char *path_ciudades)
{
    LeerMatriz(path_ciudades);
}

/* Lee la matriz de distancias desde un fichero, reservando previamente la matriz de distancia y la matriz de feromonas */
void LeerMatriz (char *fic_ciudades)
{
    FILE *fp;
    int i, j, distancia;

    if (!(fp = fopen(fic_ciudades, "r" ))) {
        fprintf(stderr,"ERROR abriendo archivo %s en modo lectura.\n", fic_ciudades);
        exit(3);
    }
    fscanf( fp, "%d", &NCiudades);

    // Reservar Memoria.
    MatrizDistancias=ReservarMatriz(NCiudades);
    if (MatrizDistancias==NULL) {
        fprintf(stderr,"[LeerMatriz] Error reserva memoria matriz distancias.\n");
        exit(4);
    }

    MatrizFeromonas = ReservarMatriz(NCiudades);
    if (MatrizFeromonas==NULL) {
        fprintf(stderr,"[LeerMatriz] Error reserva memoria matriz feromonas.\n");
        exit(4);
    }

    printf ("-------------------------------------------------------------\n");
    for (i=0; i<NCiudades; i++) {
        for (j=0; j<NCiudades; j++) {
            fscanf( fp, "%d", &distancia);
            if (distancia<0)
                distancia=0;
            printf ("%3d ", distancia);
            MatrizDistancias[i][j] = (double) distancia;
            MatrizFeromonas[i][j] = 1.0;
        }
        fscanf (fp, "\n");
        printf ("\n");
    }
    printf ("-------------------------------------------------------------\n");
}


/* Genera ciudades aleatorias e inicializa la matriz de distancias y la matriz de feromonas */
void Inicializar_Ciudades_Random(void)
{
    NCiudades = DN_CIUDADES;

    // Reservar memoria matriz distancias ciudades.
    MatrizDistancias = ReservarMatriz(NCiudades);
    if (MatrizDistancias==NULL) {
        fprintf(stderr,"[Inicializar_Ciudades_Random] Error reserva memoria matriz distancias.\n");
        exit(4);
    }

    // Reservar memoria matriz feromonas aristas ciudades.
    MatrizFeromonas = ReservarMatriz(NCiudades);
    if (MatrizFeromonas==NULL) {
        fprintf(stderr,"[Inicializar_Ciudades_Random] Error reserva memoria matriz feromonas.\n");
        exit(4);
    }

    for(int i=0; i<NCiudades; i++)
    {
        for(int j=0; j<NCiudades; j++)
        {
            /* Calculamos distancias aletoriamente en el rango [DDistanciaMinima, DDistanciaMaxima]. */
            MatrizDistancias[i][j] = abs(random_int(DDistanciaMinima, DDistanciaMaxima));
            /* Todas las aristas parten con la misma cantidad de feromona. */
            MatrizFeromonas[i][j] = 1.0;
        }
    }
}

/* Devuelve un número enero en el intervalo [begin,end]. */
int random_int(int begin, int end) {
    return (begin + rand() % (end - begin + 1));
}

/* Devuelve un número real en el intervalo [0,1]. */
double random_double(void) {
    return (double)rand() / RAND_MAX;
}


/* ******************************************************************** */
//         Funciones de reserva dinamica de memoria
/* ******************************************************************** */

// Reserva en el HEAP una matriz cuadrada de dimension ciudades.
double** ReservarMatriz(unsigned int ciudades)
{
    double** m = malloc(sizeof(double*)*ciudades);
    if (m==NULL)
        return NULL;

    m[0] = malloc(sizeof(double)*ciudades*ciudades);
    if (m[0]==NULL)
        return NULL;
    for (unsigned int i = 1; i < ciudades; i++) {
        m[i] = m[i-1]+ciudades;
    }

    return m;
}


// Libera la memoria dinamica usada por matriz "m"
void LiberarMatrizDistancias(double** matriz)
{
    free(matriz[0]);
    free(matriz);
}
