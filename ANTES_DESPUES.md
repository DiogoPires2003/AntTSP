# Antes y después: qué ha cambiado

## 0. Las matrices y los datos del programa

Antes de ver los cambios, conviene saber qué datos hay y quién los usa.

| Dato | Dónde se declara | Se crea en | Tamaño | Qué guarda |
|---|---|---|---|---|
| `MatrizDistancias` | `Tsp.h` (global) | `Tsp.c`, `ReservarMatriz` al leer el fichero | NCiudades × NCiudades | `[i][j]` = distancia de la ciudad i a la j. **No cambia nunca.** |
| `MatrizFeromonas` | `Tsp.h` (global) | `Tsp.c`, `ReservarMatriz`; todas las casillas empiezan a 1.0 | NCiudades × NCiudades | `[i][j]` = feromona del camino i→j. **Cambia en cada iteración.** |
| `Hormigas` | `Ant.h` (global, vector `TAnt`) | `main`, con `malloc(sizeof(TAnt)*NHormigas)` | NHormigas | Cada hormiga tiene su `Camino[]`, `Visitado[]`, `CiudadesVisitadas` y `Longitud`. |
| `MejorHormiga` | `AntTspSec.c` (global) | Es una variable `TAnt`, sin `malloc` | 1 hormiga | Copia de la mejor ruta encontrada hasta ahora. |
| `Hilos` | `AntTspSec.c` (global, **nuevo**) | `RepartirTrabajo`, con `malloc` | NThreads | Los identificadores `pthread_t` de los hilos. |
| `InfoHilos` | `AntTspSec.c` (global, **nuevo**) | `RepartirTrabajo`, con `malloc` | NThreads | Para cada hilo: sus hormigas `[HormigaIni, HormigaFin)` y sus filas `[FilaIni, FilaFin)`. |

**No se crean matrices nuevas.** Hay **una sola** `MatrizFeromonas`, compartida por todos los hilos. No hay una copia por hilo.

### Quién lee y quién escribe cada dato

| Dato | Fase 1: construir rutas | Fase 2: evaporar y depositar |
|---|---|---|
| `MatrizDistancias` | Se lee | No se usa |
| `MatrizFeromonas` | Se **lee** (para elegir la siguiente ciudad) | Se **escribe** |
| `Hormigas[k]` | La hormiga k la **escribe** su hilo; solo ese hilo la toca | Se **lee** (para saber qué caminos reforzar) |
| `MejorHormiga` | Se **escribe** con `MutexMejor` | No se usa |

Por eso hay una **barrera** entre las dos fases. No se puede escribir en `MatrizFeromonas` mientras otro hilo todavía la está leyendo para construir rutas.

---

## 0b. Si evaporar y depositar hacen lo mismo, ¿qué ha cambiado?

**Hacen exactamente lo mismo.** Lo único que cambia es **quién** hace **qué parte** de la matriz.

- **Antes:** un solo hilo (el `main`) recorría la matriz **entera**.
- **Después:** la matriz se reparte **por filas** entre los hilos. Cada hilo hace la misma operación, pero solo en **sus filas**. Entre todos cubren la matriz completa.

### Ejemplo con tsp4 y 2 hilos

`RepartirTrabajo` asigna las filas así:
- **Hilo 0:** filas 0 y 1 (`FilaIni=0`, `FilaFin=2`).
- **Hilo 1:** filas 2 y 3 (`FilaIni=2`, `FilaFin=4`).

```
                 col0  col1  col2  col3
   fila 0   [ H0    H0    H0    H0  ]   <- solo la toca el hilo 0
   fila 1   [ H0    H0    H0    H0  ]   <- solo la toca el hilo 0
   fila 2   [ H1    H1    H1    H1  ]   <- solo la toca el hilo 1
   fila 3   [ H1    H1    H1    H1  ]   <- solo la toca el hilo 1
```

**Evaporar:** el hilo 0 multiplica por 0,5 las filas 0 y 1, y el hilo 1 las filas 2 y 3, **a la vez**. Al terminar, toda la matriz está evaporada, igual que antes.

**Depositar:** supón que una hormiga ha hecho la ruta `0 → 1 → 2 → 3 → 0`. El código original suma en 8 casillas, porque cada camino se refuerza en los dos sentidos:

| Camino | Casilla `[from][to]` | Casilla `[to][from]` |
|---|---|---|
| 0→1 | `[0][1]` → fila 0 → **hilo 0** | `[1][0]` → fila 1 → **hilo 0** |
| 1→2 | `[1][2]` → fila 1 → **hilo 0** | `[2][1]` → fila 2 → **hilo 1** |
| 2→3 | `[2][3]` → fila 2 → **hilo 1** | `[3][2]` → fila 3 → **hilo 1** |
| 3→0 | `[3][0]` → fila 3 → **hilo 1** | `[0][3]` → fila 0 → **hilo 0** |

Ambos hilos recorren **todas** las hormigas, pero cada uno solo suma en las casillas de **sus** filas. Para eso sirven los dos `if` nuevos:

```c
if (from >= fila_ini && from < fila_fin)   // ¿la fila "from" es mía?
    MatrizFeromonas[from][to] += contribution;

if (to >= fila_ini && to < fila_fin)       // ¿la fila "to" es mía?
    MatrizFeromonas[to][from] += contribution;
```

Resultado: cada una de las 8 casillas se suma **una sola vez** y la hace **un solo hilo**.

### ¿Por qué no repartir por hormigas en vez de por filas?

Si cada hilo depositara solo la feromona de **sus** hormigas, dos hormigas de hilos distintos podrían pasar por el mismo camino, por ejemplo 0→1. Entonces los dos hilos harían `MatrizFeromonas[0][1] += ...` **a la vez**, y eso es una **condición de carrera**: se puede perder una de las dos sumas. Habría que proteger cada suma con un mutex, lo que sería muy lento.

Repartiendo **por filas**, cada casilla tiene un **único dueño**, así que no hay carrera y **no hace falta mutex**.

### ¿Por qué se mantienen `EvaporarFeromonas()` y `DepositarFeromonas()`?

Para no romper el código del profesor. Ahora simplemente llaman a la versión nueva con **todas** las filas, `(0, NCiudades)`, así que hacen lo mismo que antes. El programa concurrente no las usa: usa las versiones `...Filas`.

---

## 1. `Ant.h`

**Antes**
```c
void EvaporarFeromonas(void);
void DepositarFeromonas(void);
```

**Después**
```c
void EvaporarFeromonas(void);
void EvaporarFeromonasFilas(int fila_ini, int fila_fin);
void DepositarFeromonas(void);
void DepositarFeromonasFilas(int fila_ini, int fila_fin);
```

Se añaden dos prototipos nuevos: las mismas funciones, pero limitadas a un rango de filas.

---

## 2. `Ant.c`: evaporar

**Antes:** recorre todas las filas.
```c
void EvaporarFeromonas(void)
{
    for(int i=0; i < NCiudades; i++)
    {
        for(int j=0; j < NCiudades; j++)
        {
            MatrizFeromonas[i][j] *= (1.0 - DEVAPORATION);

            if (MatrizFeromonas[i][j] < DTAU_MIN)
                MatrizFeromonas[i][j] = DTAU_MIN;
        }
    }
}
```

**Después:** el bucle pasa a una función nueva que recorre solo las filas `[fila_ini, fila_fin)`. La función original la llama con todas las filas.
```c
void EvaporarFeromonas(void)
{
    EvaporarFeromonasFilas(0, NCiudades);
}

void EvaporarFeromonasFilas(int fila_ini, int fila_fin)
{
    for(int i=fila_ini; i < fila_fin; i++)          // <-- antes: i=0; i<NCiudades
    {
        for(int j=0; j < NCiudades; j++)
        {
            MatrizFeromonas[i][j] *= (1.0 - DEVAPORATION);

            if (MatrizFeromonas[i][j] < DTAU_MIN)
                MatrizFeromonas[i][j] = DTAU_MIN;
        }
    }
}
```

---

## 3. `Ant.c`: depositar

**Antes:** escribe en `[from][to]` y en `[to][from]` sin comprobar nada.
```c
void DepositarFeromonas(void)
{
    for(int k=0; k<NHormigas; k++)
    {
        double contribution = DQ / Hormigas[k].Longitud;

        for(int i=0; i < NCiudades; i++)
        {
            int from = Hormigas[k].Camino[i];
            int to = Hormigas[k].Camino[(i + 1) % NCiudades];

            MatrizFeromonas[from][to] += contribution;
            if (MatrizFeromonas[from][to] > DTAU_MAX)
                MatrizFeromonas[from][to] = DTAU_MAX;

            MatrizFeromonas[to][from] += contribution;
            if (MatrizFeromonas[to][from] > DTAU_MAX)
                MatrizFeromonas[to][from] = DTAU_MAX;
        }
    }
}
```

**Después:** cada escritura va dentro de un `if` y solo se hace si la fila es del hilo.
```c
void DepositarFeromonas(void)
{
    DepositarFeromonasFilas(0, NCiudades);
}

void DepositarFeromonasFilas(int fila_ini, int fila_fin)
{
    for(int k=0; k<NHormigas; k++)
    {
        double contribution = DQ / Hormigas[k].Longitud;

        for(int i=0; i < NCiudades; i++)
        {
            int from = Hormigas[k].Camino[i];
            int to = Hormigas[k].Camino[(i + 1) % NCiudades];

            if (from >= fila_ini && from < fila_fin)        // <-- nuevo
            {
                MatrizFeromonas[from][to] += contribution;
                if (MatrizFeromonas[from][to] > DTAU_MAX)
                    MatrizFeromonas[from][to] = DTAU_MAX;
            }

            if (to >= fila_ini && to < fila_fin)            // <-- nuevo
            {
                MatrizFeromonas[to][from] += contribution;
                if (MatrizFeromonas[to][from] > DTAU_MAX)
                    MatrizFeromonas[to][from] = DTAU_MAX;
            }
        }
    }
}
```

---

## 4. `AntTspSec.c`: includes y variables

**Antes**
```c
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>

#include "Ant.h"

// Prototipos Funciones:

int main(int argc, char **argv)
{
    char *CiudadesFileName=NULL, *SolucionFileName=NULL;
    int NIteraciones=DN_ITERACIONES, NThreads=1;
    int par;
    TAnt MejorHormiga;
    struct timespec inicio, fin;
```

**Después**
```c
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <pthread.h>                                        // <-- nuevo

#include "Ant.h"

typedef struct                                              // <-- nuevo: trabajo de cada hilo
{
    int HormigaIni, HormigaFin;
    int FilaIni, FilaFin;
} TInfoHilo, *PtrInfoHilo;

typedef struct                                              // <-- nuevo: barrera
{
    pthread_mutex_t Mutex;
    pthread_cond_t Cond;
    int Total, Llegados;
    unsigned long Generacion;
} TBarrera;

int NThreads=1;                                             // <-- antes era local en main
pthread_t *Hilos;
PtrInfoHilo InfoHilos;
TAnt MejorHormiga;                                          // <-- antes era local en main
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
    double mejor_anterior;                                  // <-- nuevo
    struct timespec inicio, fin;
```

`NThreads` y `MejorHormiga` pasan a ser **globales** porque los hilos tienen que verlas.

---

## 5. `AntTspSec.c`: comprobar `-t`

**Antes:** no había comprobación.

**Después:** se añade después de procesar los argumentos.
```c
    if (NThreads < 1) {
        fprintf(stderr, "Error, el numero de hilos debe ser mayor que 0.\n");
        return 2;
    }
```

---

## 6. `AntTspSec.c`: el bucle principal (el cambio importante)

**Antes:** el `main` hace todo el trabajo.
```c
    MejorHormiga.Longitud = 1e30;

    /* Bucle principal del algoritmo. Que ejecuta N Iteraciones. */
    for(Iteracion=1; Iteracion<=NIteraciones; Iteracion++)
    {
        // Se procesan todas las hormigas en cada iteración
        for(int k=0; k<NHormigas; k++)
        {
            // Inicializar Hormigas
            memset(&(Hormigas[k]),0,sizeof(TAnt));

            // Se genera la solución de la hormiga
            CrearSolucion(&(Hormigas[k]));

            // Se actualiza la mejor solución.
            if(Hormigas[k].Longitud < MejorHormiga.Longitud) {
                memcpy(&MejorHormiga,&(Hormigas[k]),sizeof(TAnt));
                printf("\nIter %d Mejor -> ",Iteracion);
                MostrarHormiga(&MejorHormiga);
                printf("\n");
            }
        }

        // Se evaporan las feromonas.
        EvaporarFeromonas();

        // Se depositan nuevas feromonas asociadas con los nuevos caminos/soluciones.
        DepositarFeromonas();

        if(Iteracion % 100 == 0 || Iteracion == 1) {
            printf("\rIter %d Mejor Camino ==>  %.1f.      ...",Iteracion, MejorHormiga.Longitud);
            //MostrarHormiga(&MejorHormiga);
        }
    }

    // Mostramos mejor solución por pantalla.
```

**Después:** el `main` crea los hilos, les da la salida en cada iteración y al final los termina. El trabajo (rutas, evaporar, depositar) pasa a la función `Trabajador` (apartado 7).
```c
    MejorHormiga.Longitud = 1e30;

    // Creación de hilos
    RepartirTrabajo();
    BarreraInicializar(&Barrera, NThreads);
    CrearHilos();

    /* Bucle principal del algoritmo. Que ejecuta N Iteraciones. */
    for(Iteracion=1; Iteracion<=NIteraciones; Iteracion++)
    {
        mejor_anterior = MejorHormiga.Longitud;

        EjecutarIteracion(Iteracion);                 // <-- sustituye al for de hormigas + evaporar + depositar

        if(MejorHormiga.Longitud < mejor_anterior) {  // <-- el "Mejor ->" se imprime aquí, una vez por iteración
            printf("\nIter %d Mejor -> ",Iteracion);
            MostrarHormiga(&MejorHormiga);
            printf("\n");
        }

        if(Iteracion % 100 == 0 || Iteracion == 1) {
            printf("\rIter %d Mejor Camino ==>  %.1f.      ...",Iteracion, MejorHormiga.Longitud);
            //MostrarHormiga(&MejorHormiga);
        }
    }

    // Finalización de hilos
    FinalizarHilos();

    // Mostramos mejor solución por pantalla.
```

El resto del `main` (mostrar el resultado y escribir el fichero) **no cambia**.

---

## 7. A dónde ha ido el código del bucle: `Trabajador`

Cada hilo ejecuta este código en cada iteración. Compáralo con el bucle de **antes**:

| Antes (en `main`) | Después (en `Trabajador`) |
|---|---|
| `for(k=0; k<NHormigas; k++)` | `for(k=info->HormigaIni; k<info->HormigaFin; k++)`: solo sus hormigas |
| `if (...) memcpy(&MejorHormiga, ...)` | Igual, pero con `MutexMejor` y una vez por hilo |
| `EvaporarFeromonas();` | `BarreraEsperar` y después `EvaporarFeromonasFilas(sus filas)` |
| `DepositarFeromonas();` | `DepositarFeromonasFilas(sus filas)` |

```c
void *Trabajador(void *arg)
{
    PtrInfoHilo info = (PtrInfoHilo) arg;
    int iteracion = 0, mejor_local;

    while (1)
    {
        // Esperar a que el main dé la salida
        // Mutex
        ComprobarError(pthread_mutex_lock(&MutexControl), "...");
        pthread_cleanup_push(DesbloquearMutex, &MutexControl);
        // Variable de condición
        while (!FinTrabajo && IteracionActual == iteracion)
            ComprobarError(pthread_cond_wait(&CondInicio, &MutexControl), "...");
        iteracion = FinTrabajo ? 0 : IteracionActual;
        pthread_cleanup_pop(1);

        if (iteracion == 0)
            break;

        // Se procesan todas las hormigas en cada iteración   (IGUAL QUE ANTES, pero solo las suyas)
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

        // Se actualiza la mejor solución.                    (ANTES sin mutex)
        if (mejor_local >= 0)
        {
            // Mutex
            ComprobarError(pthread_mutex_lock(&MutexMejor), "...");
            if (Hormigas[mejor_local].Longitud < MejorHormiga.Longitud)
                memcpy(&MejorHormiga, &(Hormigas[mejor_local]), sizeof(TAnt));
            // Mutex
            ComprobarError(pthread_mutex_unlock(&MutexMejor), "...");
        }

        BarreraEsperar(&Barrera);                             // NUEVO: esperar a que todas las hormigas acaben

        // Se evaporan las feromonas.                         (ANTES: EvaporarFeromonas())
        EvaporarFeromonasFilas(info->FilaIni, info->FilaFin);

        // Se depositan nuevas feromonas ...                  (ANTES: DepositarFeromonas())
        DepositarFeromonasFilas(info->FilaIni, info->FilaFin);

        // Avisar al main de que este hilo ha terminado
        // Mutex
        ComprobarError(pthread_mutex_lock(&MutexControl), "...");
        HilosPendientes--;
        // Variable de condición
        if (HilosPendientes == 0)
            ComprobarError(pthread_cond_signal(&CondFin), "...");
        // Mutex
        ComprobarError(pthread_mutex_unlock(&MutexControl), "...");
    }

    return NULL;
}
```

---

## 8. Funciones que antes no existían

Están todas en `AntTspSec.c`, después del `main`:

| Función | Línea | Para qué |
|---|---|---|
| `ComprobarError` | 180 | Comprueba los errores de pthreads. |
| `DesbloquearMutex` | 188 | Libera el mutex si se cancela un hilo. |
| `BarreraInicializar` | 193 | Inicializa la barrera. |
| `BarreraEsperar` | 202 | Hace esperar a cada hilo hasta que llegan todos. |
| `RepartirTrabajo` | 229 | Reparte hormigas y filas entre los hilos. |
| `CrearHilos` | 250 | Llama a `pthread_create`; si falla, hace `pthread_cancel` y `pthread_join`. |
| `EjecutarIteracion` | 270 | El `main` da la salida y espera a que acaben los hilos. |
| `FinalizarHilos` | 288 | Avisa del final y hace `pthread_join`. |
| `Trabajador` | 303 | Lo que ejecuta cada hilo (apartado 7). |

---

## 9. Lo que NO ha cambiado

- `Tsp.c`, `Tsp.h` y el `Makefile`.
- `CrearSolucion`, la selección de ciudades y `rand()`.
- El procesamiento de argumentos, `srand(5)`, la carga de ciudades y el `malloc` de las hormigas.
- La medida de tiempo, los mensajes finales y la escritura del fichero de solución.
