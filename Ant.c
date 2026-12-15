//
// Created by Fernando Cores Prado on 22/07/2026.
//

#include <stdlib.h>
#include <math.h>

#include "Ant.h"

#include <stdio.h>

// Variables globales
PtrAnt Hormigas=NULL;
int NHormigas=DN_HORMIGAS, Iteracion;


/* Genera el recorrido completo para una hormiga. La hormiga:
    1. Elige una ciudad inicial.
    2. Va seleccionando ciudades.
    3. Calcula la longitud final.
*/
void CrearSolucion(PtrAnt ant)
{
    for(int i=0; i < NCiudades; i++)
        ant->Visitado[i] = 0;

    //int start = rand() % NCiudades;
    int start = 0;

    ant->Camino[0] = start;
    ant->Visitado[start] = 1;
    ant->Longitud = 0;
    ant->CiudadesVisitadas++;

    int current = start;
    //printf("Iter %4d: Ant %d Camino: %d-[",Iteracion,(int) (ant-Hormigas),current);fflush(stdout);

    for(int step=1; step < NCiudades; step++)
    {
        int next = EscogerSiguienteCiudad(ant, current);

        ant->Camino[step] = next;
        ant->Visitado[next] = 1;
        ant->Longitud += MatrizDistancias[current][next];
        ant->CiudadesVisitadas++;

        //printf("%d]->%d-[",(int)MatrizDistancias[current][next],next); fflush(stdout);
        current = next;
    }
    ant->Longitud += MatrizDistancias[current][start];
    //printf("%d]->%d ==> %d.\n",(int)MatrizDistancias[current][start],start, (int)ant->Longitud); fflush(stdout);
}


/* Selecciona la siguiente ciudad a visitar. Utiliza la regla probabilística clásica:  P(i,j) proporcional a: τ(i,j)^α * η(i,j)^β
   donde:  τ = feromona, η = 1/distancia
*/

int EscogerSiguienteCiudad(PtrAnt ant, int current)
{
    double probabilities[DMAX_CIUDADES];
    double total = 0.0;

    // Implementación la exploración ε-greedy. A la hora de escoger la siguiente ciudad existe una probabilidad de DProbAletoria
    // de seleccionarla aleatoriamente.
    if (random_double()<DProbAletoria)
        return SeleccionarCiudadNoVisitadaMasCercana(ant,current);

    // Calculamos probabilidades selección
    for(int j=0; j<NCiudades; j++)
    {
        // No podemos visitar una ciudad que ya forme parte del recorrido.
        if (ant->Visitado[j])
        {
            probabilities[j] = 0.0;
            continue;
        }

        // Calculamos probabilidades de selección de esta ciudad.
        double tau = pow(MatrizFeromonas[current][j], DALPHA);
        double eta = pow( 1.0 / (MatrizDistancias[current][j] + 1e-6), DBETA);

        probabilities[j] = tau * eta;
        total += probabilities[j];
    }

    /* Protección frente a underflow. Si total es demasiado pequeño, elegimos una ciudad disponible más cercana. */
    if(total < 1e-50) {
        printf("Ciudad mas Cercana:");
        return SeleccionarCiudadNoVisitadaMasCercana(ant,current);
    }

    // Seleccionamos ciudad en función de la probabilidad calculada y el metodo de la ruleta.
    double r = (random_double()+1e-40) * total;
    double cumulative = 0.0;

    for(int j=0; j<NCiudades; j++)
    {
        cumulative += probabilities[j];

        if(r <= cumulative)
            return j;
    }

    /* Si con las probabilidades no se selecciona ninguna ciudad, entonces escoger la más cercana*/
    return SeleccionarCiudadNoVisitadaMasCercana(ant,current);
}


/* Seleccionar ciudad aleatoriamente */
int SeleccionarAleatoriamenteCiudadNoVisitada(PtrAnt ant)
{
    int candidatos[NCiudades];
    int count = 0;

    for(int j = 0; j < NCiudades; j++)
    {
        if(!ant->Visitado[j])
            candidatos[count++] = j;
    }

    if(count == 0)
        return -1;

    return candidatos[rand() % count];
}


/* Seleccionar ciudad más cercana en el caso de que la probabilidad total sea casi 0 */
int SeleccionarCiudadNoVisitadaMasCercana(PtrAnt ant, int current)
{
    double mejor_distancia = 1e30;
    int mejor_ciudad = -1;

    for(int j = 0; j < NCiudades; j++)
    {
        if(ant->Visitado[j])
            continue;

        if(MatrizDistancias[current][j] < mejor_distancia)
        {
            mejor_distancia = MatrizDistancias[current][j];
            mejor_ciudad = j;
        }
    }

    return mejor_ciudad;
}

/* Simula la evaporación natural de las feromonas. Evita que las decisiones antiguas dominen indefinidamente. */
// Cada hilo evapora solo sus filas [fila_ini, fila_fin), así ningún otro hilo escribe en ellas.
void EvaporarFeromonas(int fila_ini, int fila_fin)
{
    for(int i=fila_ini; i < fila_fin; i++)
    {
        for(int j=0; j < NCiudades; j++)
        {
            MatrizFeromonas[i][j] *= (1.0 - DEVAPORATION);

            if (MatrizFeromonas[i][j] < DTAU_MIN)
                MatrizFeromonas[i][j] = DTAU_MIN;
        }
    }
}

/* Cada hormiga refuerza las aristas utilizadas en su solución. Las rutas más cortas depositan
   más cantidad de feromona. */

// cambio de passar matriz entera al main a passar una porcion a cada hilo
void DepositarFeromonas(int fila_ini, int fila_fin)
{
    for(int k=0; k<NHormigas; k++)
    {
        double contribution = DQ / Hormigas[k].Longitud;

        for(int i=0; i < NCiudades; i++)
        {
            int from = Hormigas[k].Camino[i];
            int to = Hormigas[k].Camino[(i + 1) % NCiudades];

            if (from >= fila_ini && from < fila_fin)
            {
                MatrizFeromonas[from][to] += contribution;
                if (MatrizFeromonas[from][to] > DTAU_MAX)
                    MatrizFeromonas[from][to] = DTAU_MAX;
            }

            if (to >= fila_ini && to < fila_fin)
            {
                MatrizFeromonas[to][from] += contribution;
                if (MatrizFeromonas[to][from] > DTAU_MAX)
                    MatrizFeromonas[to][from] = DTAU_MAX;
            }
        }
    }
}


void MostrarHormiga(PtrAnt ant)
{
    MostrarHormigaFichero(ant, stdout);
}

void MostrarHormigaFichero(PtrAnt ant, FILE* fic)
{
    int c;

    fprintf(fic," Ciudades Visitadas: %d Camino: %d-[",ant->CiudadesVisitadas, ant->Camino[0]);
    for (c=1;c<ant->CiudadesVisitadas;c++)
        fprintf(fic,"%d]->%d-[",(int)MatrizDistancias[ant->Camino[c-1]][ant->Camino[c]],ant->Camino[c]);
    fprintf(fic,"%d]->%d ==> %d.",(int)MatrizDistancias[ant->Camino[c-1]][ant->Camino[0]],ant->Camino[0], (int)ant->Longitud);
}
