//
// Created by Fernando Cores Prado on 22/07/2026.
//

#ifndef ANTTSP_CITIES_H
#define ANTTSP_CITIES_H

// Constantes
#define DN_CIUDADES      20
#define DMAX_CIUDADES    100
#define DDistanciaMinima 1
#define DDistanciaMaxima 10

// Variables globales.
extern int NCiudades;
extern double **MatrizDistancias, **MatrizFeromonas;

// Prototipos funciones
void Inicializar_Ciudades_Fichero(char *fic_ciudades);
void LeerMatriz (char* fic_ciudades);
void Inicializar_Ciudades_Random(void);
int random_int(int begin, int end);
double random_double(void);
// Gestión memoria.
double** ReservarMatriz(unsigned int ciudades);
void LiberarMatrizDistancias(double** m);


#endif //ANTTSP_CITIES_H
