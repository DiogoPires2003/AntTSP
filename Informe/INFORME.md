# Práctica 2: AntTSP concurrente con pthreads

**Sistemas Concurrentes y Paralelos, 2026-27. Grau Informàtica**

- XXXXXXXXX, Diogo Filipe Alves Pires
- *(autor 2, si lo hay)*

> **Borrador preliminar.** Las partes marcadas con **[COMPLETAR]** están pendientes de revisar o ampliar antes de entregar.

---

## 1. Introducción

El objetivo de la práctica es convertir la versión secuencial del algoritmo de optimización por colonia de hormigas (ACO) para el TSP en una versión concurrente con pthreads.

Según el enunciado, deben ejecutarse en paralelo la **construcción de las rutas** y el **depósito de feromona** de cada hormiga. Además:
- los hilos se crean una sola vez;
- no puede haber condiciones de carrera ni espera activa;
- hay que usar mutex, barreras y variables de condición.

---

## 2. Hardware y entorno de pruebas

| Característica | Valor |
|---|---|
| Equipo | Apple MacBook con chip **Apple M2** |
| Núcleos | **8 núcleos**: 4 de rendimiento (P-cores) y 4 de eficiencia (E-cores) |
| Hilos hardware | 8 (sin SMT/Hyper-Threading) |
| Memoria | 16 GB |
| Caché L2 | 4 MB (P-cores) |
| Sistema operativo | macOS 27.0.1 |
| Compilador | Apple clang 21.0.0, con el `Makefile` original (`-O3 -pg`) |

**[COMPLETAR]** Si se repiten las pruebas en el laboratorio o en otro equipo, añadir aquí sus características.

---

## 3. Diseño de la solución

### 3.1 Esquema general

Se ha usado un esquema **master-worker con hilos persistentes y reparto estático**:

- **Master (hilo `main`):** crea los hilos una única vez, da la salida de cada iteración, espera a que todos terminen y, al final, los finaliza. No hace cálculo del algoritmo.
- **Workers (función `Trabajador`):** cada uno construye las rutas de su bloque de hormigas, actualiza la mejor solución global y evapora y deposita feromona en su bloque de filas de la matriz.

Cada iteración de un worker tiene estos pasos:

```
            main                               worker i  (i = 0..T-1)
            ────                               ──────────────────────
 RepartirTrabajo / CrearHilos ──────────────►  espera en CondInicio
 for cada iteración:
   broadcast(CondInicio) ───────────────────►  despierta
                                               construye rutas de sus hormigas
                                               actualiza MejorHormiga  (MutexMejor)
                                               ══════ BARRERA ══════  (espera a todos)
                                               evapora sus filas
                                               deposita en sus filas
   espera en CondFin  ◄──────── signal ──────  el último hilo avisa al main
   imprime progreso
 FinalizarHilos: broadcast + pthread_join
```

### 3.2 Reparto del trabajo (balanceo)

`RepartirTrabajo` divide el trabajo en **bloques contiguos**:

- **Hormigas:** cada hilo recibe `NHormigas / T` hormigas. Las `NHormigas % T` sobrantes se reparten entre los primeros hilos, una a cada uno. Así, la carga de dos hilos se diferencia como mucho en una hormiga. Por ejemplo, 1000 hormigas entre 6 hilos queda 167, 167, 167, 167, 166, 166.
- **Filas de la matriz de feromonas:** se reparten de la misma forma. Cada hilo es el **único** que escribe en sus filas.

Todo el trabajo queda asignado: entre todos los hilos se cubren todas las hormigas y todas las filas.

### 3.3 Estructuras compartidas y cómo se protegen

| Estructura | Accesos | Protección |
|---|---|---|
| `MatrizDistancias` | Solo lectura | No necesita |
| `MatrizFeromonas` | Lectura en la fase de rutas, escritura en la de feromonas | **Barrera** entre las dos fases y **reparto por filas** en la escritura |
| `Hormigas[k]` | Solo la escribe el hilo dueño de la hormiga k | No necesita (no hay datos compartidos) |
| `MejorHormiga` | La escriben todos los hilos | **Mutex `MutexMejor`** |
| `IteracionActual`, `HilosPendientes`, `FinTrabajo` | Coordinación main ↔ workers | **Mutex `MutexControl`** y las variables de condición `CondInicio` y `CondFin` |

### 3.4 Mecanismos de sincronización usados

1. **Mutex:**
   - `MutexMejor` protege la mejor solución global. Cada hilo calcula primero su mejor hormiga local y coge el mutex **una sola vez por iteración**, no una vez por hormiga. Así se reduce la contención.
   - `MutexControl` protege las variables de coordinación entre el master y los workers.
2. **Variables de condición:**
   - `CondInicio`: el master hace `broadcast` para lanzar cada iteración o para indicar el final.
   - `CondFin`: el último worker en terminar hace `signal` al master.

   Todas las esperas usan `pthread_cond_wait` dentro de un `while`, para protegerse de los despertares espurios. **No hay espera activa.**
3. **Barrera:** separa la construcción de rutas de la actualización de feromonas. Así nadie modifica la matriz mientras otro hilo la está leyendo. Se ha implementado con un mutex, una variable de condición y un contador de generación, porque **macOS no ofrece `pthread_barrier_t`** (ver el apartado 4).

### 3.5 Evaporación y depósito por filas

Las funciones `EvaporarFeromonas` y `DepositarFeromonas` reciben ahora el rango de filas `[fila_ini, fila_fin)`:

- **Evaporar:** cada hilo multiplica por 0,5 solo sus filas.
- **Depositar:** cada hilo recorre **todas** las hormigas, pero solo suma en `[from][to]` si la fila `from` es suya, y en `[to][from]` si la fila `to` es suya.

Así, **cada casilla tiene un único hilo que escribe en ella** y no hace falta mutex en la matriz. Si se repartiera por hormigas, dos hilos podrían sumar a la vez en la misma arista y se produciría una condición de carrera.

### 3.6 Control de errores y cancelación

- Todas las llamadas a pthreads se comprueban con `ComprobarError`, que muestra el error con `strerror` y termina el programa.
- Si falla un `pthread_create`, se cancelan con `pthread_cancel` los hilos ya creados (están bloqueados en `pthread_cond_wait`, que es un punto de cancelación), se espera a que terminen con `pthread_join` y se termina el programa.
- Con `pthread_cleanup_push` y `pthread_cleanup_pop` se asegura que un hilo cancelado dentro de `cond_wait` libera el mutex y no bloquea al resto.
- Se comprueba que `-t` sea mayor que 0.

---

## 4. Problemas encontrados y soluciones

| Problema | Solución |
|---|---|
| **macOS no implementa `pthread_barrier_t`** (es opcional en POSIX) | Barrera propia con un mutex, una variable de condición y un contador de **generación**, que permite reutilizarla en todas las iteraciones sin que un hilo rápido se cuele en la siguiente. |
| **Carrera al depositar feromona:** dos hormigas de hilos distintos pueden compartir una arista | Reparto de la **escritura por filas** en lugar de por hormigas: cada casilla tiene un único dueño y no hace falta mutex. |
| **Modificar feromonas mientras otros hilos aún construyen rutas** | **Barrera** entre las dos fases. |
| **Contención en la mejor solución** si se bloquea el mutex por cada hormiga | Mejor **local** por hilo y una única actualización protegida por iteración. |
| **Despertares espurios** en `pthread_cond_wait` | Todas las esperas dentro de un `while` que vuelve a comprobar la condición. |
| **Cancelar un hilo bloqueado deja el mutex cogido** | `pthread_cleanup_push(DesbloquearMutex, ...)`. |
| **Imprimir la mejor solución:** el original la imprimía dentro del bucle de hormigas | El master la imprime una vez por iteración, cuando todos los hilos están parados. |
| **Generador `rand()` compartido** (ver el apartado 6) | Se ha mantenido el `rand()` original. **[COMPLETAR: justificar la decisión o cambiarla]** |

---

## 5. Análisis de prestaciones

### 5.1 Metodología

- **Versión secuencial:** el código original sin modificar, compilado con el mismo `Makefile`.
- **Versión concurrente:** con 1, 2, 3, 4, 6, 8, 12 y 16 hilos.
- **Casos:** `tsp40` y `tsp50`, con **1000 hormigas y 1000 iteraciones** (`-h 1000 -i 1000`).
- **Repeticiones:** 3 por configuración. Se usa la **mediana**.
- **Tiempo:** el que muestra el propio programa (`clock_gettime(CLOCK_MONOTONIC)`), que mide solo el algoritmo, sin la lectura del fichero.

**[COMPLETAR]** Opcionalmente, repetir con `-i 10000`, el caso grande del enunciado.

### 5.2 Resultados

**tsp40** (secuencial: **7,67 s**)

| Hilos | Tiempo (s) | Speedup | Eficiencia |
|---:|---:|---:|---:|
| 1 | 7,90 | 0,97 | 0,97 |
| 2 | 4,19 | 1,83 | 0,92 |
| 3 | 2,94 | 2,60 | 0,87 |
| 4 | 2,33 | **3,29** | 0,82 |
| 6 | 2,68 | 2,86 | 0,48 |
| 8 | 2,38 | 3,22 | 0,40 |
| 12 | 2,24 | 3,42 | 0,28 |
| 16 | 2,27 | 3,37 | 0,21 |

**tsp50** (secuencial: **12,07 s**)

| Hilos | Tiempo (s) | Speedup | Eficiencia |
|---:|---:|---:|---:|
| 1 | 12,26 | 0,98 | 0,98 |
| 2 | 6,45 | 1,87 | 0,94 |
| 3 | 4,54 | 2,66 | 0,89 |
| 4 | 3,55 | **3,40** | 0,85 |
| 6 | 4,00 | 3,02 | 0,50 |
| 8 | 3,40 | 3,55 | 0,44 |
| 12 | 3,29 | 3,67 | 0,31 |
| 16 | 3,35 | 3,60 | 0,23 |

Speedup = T_secuencial / T_concurrente. Eficiencia = Speedup / hilos.

![Tiempo de ejecución](grafica_tiempos.svg)

![Speedup](grafica_speedup.svg)

### 5.3 Discusión

1. **La versión concurrente es más rápida que la secuencial** en los dos ficheros grandes: hasta **×3,4** en `tsp40` y **×3,7** en `tsp50`. El objetivo del enunciado se cumple.
2. **Con 1 hilo, el coste de la concurrencia es pequeño:** un 2-3 % más lento que la secuencial, por la creación del hilo y la sincronización de cada iteración (broadcast, barrera y signal). Es muy poco comparado con el trabajo de cada iteración.
3. **De 1 a 4 hilos el escalado es casi lineal,** con una eficiencia del 82-94 %. Estos hilos se ejecutan en los 4 **núcleos de rendimiento** del M2.
4. **Con 6 hilos el tiempo empeora respecto a 4.** Es una anomalía aparente que se explica por la arquitectura heterogénea del M2:
   - Con 6 hilos, el sistema ejecuta 4 en P-cores y 2 en E-cores, que son bastante más lentos.
   - El reparto es estático y equitativo (unas 167 hormigas por hilo), así que los hilos de los E-cores tardan más.
   - Como hay una **barrera** en cada iteración, todos los hilos esperan al más lento.
5. **Con 8 hilos se recupera,** porque los 8 núcleos están ocupados y el sistema operativo reparte mejor. Aun así, la ganancia respecto a 4 hilos es pequeña, porque los E-cores aportan mucho menos que los P-cores.
6. **Con más hilos que núcleos (12 y 16) no hay mejora** y el tiempo se estabiliza. Más hilos que núcleos solo añaden cambios de contexto. Al tener cada hilo menos trabajo, la carga se equilibra algo mejor entre los P-cores y los E-cores, lo que compensa ese coste.
7. **`tsp50` escala algo mejor que `tsp40`,** porque cada iteración tiene más trabajo (rutas más largas) y el coste fijo de sincronización pesa proporcionalmente menos.
8. **Otro límite del escalado:** el generador `rand()` es compartido por todos los hilos. Los accesos a su estado interno se serializan en parte.

**[COMPLETAR]** Posibles mejoras que se podrían comentar: reparto dinámico (por ejemplo, una cola de hormigas) para aprovechar los E-cores, o un generador aleatorio por hilo.

---

## 6. Corrección de los resultados

| Fichero | Longitud óptima conocida | Secuencial | Concurrente (rango obtenido) |
|---|---|---|---|
| tsp4 | 9 | 9 | 9 |
| tsp5 | 28 | 28 | 28 |
| tsp40 | 290 | 397 | 361 – 397 |
| tsp50 | 331 | 434 | 432 – 443 |

- En los casos pequeños, la versión concurrente encuentra el óptimo con cualquier número de hilos.
- En los grandes, las soluciones son de **la misma calidad** que la secuencial. ACO es un método heurístico, así que no garantiza el óptimo.
- Con más de un hilo, el resultado **puede variar ligeramente entre ejecuciones**. Se debe a que todos los hilos comparten el estado de `rand()` y el orden en que piden números depende de la planificación del sistema operativo.

**[COMPLETAR]** Decidir cómo se justifica este no determinismo o si se corrige (por ejemplo, con un generador por hilo y una semilla fija por hilo). La rúbrica penaliza la ejecución no determinista.

---

## 7. Conclusiones

**[COMPLETAR]** Ideas a desarrollar:

- La versión concurrente cumple los requisitos:
  - los hilos se crean una sola vez;
  - el trabajo está balanceado;
  - no hay condiciones de carrera;
  - no hay espera activa;
  - se usan mutex, variables de condición y barrera.
- Se obtiene un speedup de alrededor de ×3,5 en un M2 de 8 núcleos (4 P + 4 E).
- El escalado está limitado por la arquitectura heterogénea, la barrera de cada iteración (siempre se espera al hilo más lento) y el generador aleatorio compartido.

---

## Pendiente antes de entregar

- [ ] Poner el NIF en el informe y en la cabecera de `AntTspSec.c`.
- [ ] Revisar y completar los apartados marcados con **[COMPLETAR]**.
- [ ] Decidir sobre `rand()` (no determinismo).
- [ ] Exportar el informe a PDF (las gráficas son los ficheros `.svg` de esta carpeta).
- [ ] Incluir el PDF en `AlvesPiresPRA2.tgz` junto con `*.c`, `*.h` y `Makefile`.
