# Práctica 2: apuntes para la defensa

## 1. Idea general

En cada iteración hay dos fases:

1. **Construcción de rutas.** Cada hormiga construye su ruta. Solo se **leen** las matrices globales y cada hormiga escribe en su propia estructura, así que todas pueden trabajar a la vez.
2. **Actualización de feromonas.** Se evapora y se deposita feromona. Aquí sí se **escribe** en la matriz compartida.

La fase 2 no puede empezar hasta que **todas** las hormigas hayan acabado la fase 1, y la siguiente iteración no empieza hasta que acaba la fase 2.

---

## 2. Cambios en `Ant.c` y `Ant.h`

Se modifican las dos funciones originales: ahora reciben el rango de filas como parámetros.

- **`EvaporarFeromonas(fila_ini, fila_fin)`** (`Ant.c:151`): la evaporación original, pero solo en las filas `[fila_ini, fila_fin)`.
- **`DepositarFeromonas(fila_ini, fila_fin)`** (`Ant.c:168`): recorre **todas** las hormigas, pero solo suma en una casilla si su fila es del hilo:
  - `[from][to]` solo si `from` es una de sus filas.
  - `[to][from]` solo si `to` es una de sus filas.

Las versiones sin parámetros `(void)` ya no existen. Con `(0, NCiudades)` harían lo mismo que el original.

**Por qué:** cada casilla de la matriz la escribe **un solo hilo**, así que no hay condiciones de carrera y no hace falta mutex en las feromonas.

---

## 3. Cambios en `AntTspSec.c`

### Estructuras y variables nuevas

- **`TInfoHilo`** (línea 18): lo que le toca a cada hilo, es decir, su rango de hormigas y su rango de filas.
- **`TBarrera`** (línea 24): barrera hecha a mano con mutex, variable de condición, `Total`, `Llegados` y `Generacion`. Está hecha a mano porque **macOS no tiene `pthread_barrier_t`**.
- **Globales:**
  - `NThreads`, `Hilos` e `InfoHilos`.
  - `MejorHormiga`, protegida por `MutexMejor`.
  - `MutexControl`, `CondInicio` y `CondFin`, más tres variables: `IteracionActual`, `HilosPendientes` y `FinTrabajo`.

### Funciones nuevas

| Función | Qué hace |
|---|---|
| `RepartirTrabajo` | Reparte hormigas y filas en bloques. Los `resto` primeros hilos reciben uno más (50 hormigas entre 4 hilos: 13, 13, 12, 12). |
| `CrearHilos` | Crea los hilos **una vez**. Si uno falla, hace `pthread_cancel` y `pthread_join` de los ya creados y sale. |
| `EjecutarIteracion` | El `main` actualiza `IteracionActual`, hace `broadcast(CondInicio)` y se duerme en `CondFin` hasta que `HilosPendientes == 0`. |
| `FinalizarHilos` | Pone `FinTrabajo = 1`, hace `broadcast` y `pthread_join` de todos los hilos. |
| `BarreraEsperar` | El último en llegar incrementa `Generacion` y hace `broadcast`. Los demás duermen hasta que cambia la generación. |
| `ComprobarError` | Si una función pthread devuelve un valor distinto de 0, muestra el error y sale. |
| `DesbloquearMutex` | Se usa con `pthread_cleanup_push`: si cancelan un hilo dentro de `cond_wait`, libera el mutex. |

### Lo que hace cada hilo en cada iteración (`Trabajador`)

1. **Espera la salida:** `cond_wait(CondInicio)` hasta que cambia `IteracionActual` o `FinTrabajo == 1`.
2. **Construye sus hormigas:** con `memset` y `CrearSolucion`, como en el original, y guarda su **mejor local**.
3. **Actualiza la mejor global** con `MutexMejor`. Solo coge el mutex una vez por iteración, no una por hormiga.
4. **Barrera:** nadie toca las feromonas hasta que **todas** las hormigas han terminado su ruta.
5. **Evapora y deposita** solo en sus filas.
6. **Avisa al `main`:** `HilosPendientes--`, y el último en terminar hace `signal(CondFin)`.

### Cambios en `main`

- Comprueba que `-t` sea al menos 1. Si no, el reparto dividiría entre 0.
- Antes del bucle llama a `RepartirTrabajo`, `BarreraInicializar` y `CrearHilos`.
- Dentro del bucle, en vez del `for` de hormigas, evaporar y depositar, solo llama a `EjecutarIteracion(Iteracion)`.
- El mensaje "Mejor" se imprime **una vez por iteración**, si la mejor solución ha mejorado.
- Después del bucle llama a `FinalizarHilos`.

---

## 4. Dónde está cada cosa (`AntTspSec.c`)

En el código, estos puntos llevan las etiquetas `// Creación de hilos`, `// Finalización de hilos`, `// Mutex` y `// Variable de condición`.

### 🧵 Creación y fin de los hilos

| Qué | Línea |
|---|---|
| Se llama a reparto, barrera y creación (en `main`) | 128, 129, 130 |
| `RepartirTrabajo` | 229 |
| **`pthread_create`** | 257 |
| **`pthread_cancel`** si falla la creación, y su `pthread_join` | 262, 264 |
| `FinalizarHilos()` (llamada en `main`) | 152 |
| **`pthread_join`** final | 300 |
| Función `Trabajador` | 303 |

### 🚧 Barrera

| Qué | Línea |
|---|---|
| Estructura `TBarrera` | 24 |
| Variable `Barrera` | 41 |
| `BarreraInicializar` | 193 |
| `BarreraEsperar` | 202 |
| └ el último en llegar despierta a todos (`broadcast`) | 217 |
| └ el resto espera (`cond_wait`) | 223 |
| **Dónde se usa** (entre construir rutas y tocar feromonas) | **347** |

### 💤 Variables de condición (esperas)

| Qué | Línea |
|---|---|
| Declaración de `CondInicio` y `CondFin` | 38, 39 |
| El `main` da la salida (`broadcast CondInicio`) | 278 |
| **El `main` espera a que acaben todos** (`cond_wait CondFin`) | **282** |
| **El hilo espera la salida** (`cond_wait CondInicio`) | **315** |
| El último hilo despierta al `main` (`signal CondFin`) | 360 |
| El `main` avisa del final (`broadcast CondInicio`) | 294 |

### 🔒 Mutex

| Qué | Línea |
|---|---|
| Declaración de `MutexMejor` y `MutexControl` | 36, 37 |
| **`MutexMejor`**, que protege la mejor solución | lock 340, unlock 344 |
| `MutexControl` en el hilo (esperar la salida) | 311 a 317 |
| `MutexControl` en el hilo (avisar de que ha terminado) | 356 a 362 |
| `MutexControl` en el `main` | 273 a 285 y 291 a 296 |

### 🛑 Cancelación y control de errores

| Qué | Línea |
|---|---|
| `ComprobarError` | 180 |
| `DesbloquearMutex` | 188 |
| `pthread_cleanup_push` y `pop` en el hilo | 312 y 317 |
| `pthread_cleanup_push` y `pop` en la barrera | 208 y 226 |

### 🐜 Trabajo de cada hilo (dentro de `Trabajador`)

| Qué | Línea |
|---|---|
| Construir sus hormigas y su mejor local | entre la 322 y la 345 |
| Evaporar sus filas | 350 (la función está en `Ant.c:151`) |
| Depositar en sus filas | 353 (la función está en `Ant.c:168`) |

**Los tres puntos clave para enseñar:** la creación (línea 257), la barrera (347) y las esperas del hilo (315) y del `main` (282).

---

## 5. Preguntas que te pueden hacer

- **¿Dónde hay espera activa?** En ningún sitio. Todas las esperas son con `pthread_cond_wait`, que duerme el hilo y no gasta CPU.
- **¿Por qué el `while` alrededor de `cond_wait`?** Por los despertares espurios: el hilo puede despertarse sin que nadie le haya avisado.
- **¿Por qué la barrera?** Para no modificar las feromonas mientras otro hilo todavía las está leyendo para construir rutas.
- **¿Por qué una barrera propia?** Porque `pthread_barrier_t` no existe en macOS.
- **¿Por qué no hay mutex en las feromonas?** Porque cada hilo escribe solo en sus filas, y cada casilla tiene un único hilo que escribe en ella.
- **¿Por qué una mejor local por hilo?** Para coger `MutexMejor` una vez por iteración en vez de una por hormiga, lo que reduce la contención.
- **¿Cómo se reparte la carga?** En bloques contiguos. Los `resto` primeros hilos reciben un elemento más, así que la carga difiere como mucho en una hormiga.
- **¿Por qué los hilos se crean una sola vez?** Porque crear hilos es caro. Los mismos hilos se reutilizan en todas las iteraciones y se coordinan con `CondInicio` y `CondFin`.
- **¿Qué pasa si falla `pthread_create`?** Se cancelan los hilos ya creados con `pthread_cancel`. Están dormidos en `cond_wait`, que es un punto de cancelación. Después se hace `pthread_join` de esos hilos y el programa sale. `pthread_cleanup_push` libera el mutex.
- **¿Por qué el resultado cambia con varios hilos?** Porque todos comparten el estado de `rand()`, y el orden en que piden números cambia en cada ejecución.
- **¿Qué hace el `main` durante la iteración?** Nada de trabajo: duerme en `CondFin` hasta que acaban todos los hilos. Después imprime el progreso.

---

## 6. Tiempos medidos

Medidos en un Apple M2 de 8 núcleos (4 de rendimiento y 4 de eficiencia), con `tsp50`, 1000 hormigas y 200 iteraciones:

| Hilos | Tiempo | Speedup |
|---|---|---|
| 1 | 2,42 s | ×1,0 |
| 2 | 1,29 s | ×1,9 |
| 4 | 0,70 s | ×3,5 |
| 8 | 0,71 s | ×3,4 |

De 4 a 8 hilos casi no mejora por dos motivos:
- Los 4 núcleos de eficiencia son más lentos.
- Todos los hilos comparten `rand()`.

---

## 7. Riesgos según la rúbrica

| Criterio | Estado |
|---|---|
| No determinismo (−1 a −5) | ⚠️ Con varios hilos el resultado varía por `rand()`. |
| Condiciones de carrera (−2) | ⚠️ El estado de `rand()` es compartido entre hilos. |
| Informe (−1) | ❌ Pendiente. |
| Control de errores en argumentos (−0,25) | ⚠️ Se procesan como en el original. |
| Todo lo demás (mutex, condiciones, barrera, sin espera activa, reparto, cancelación, número de hilos, prestaciones) | ✅ |

**Antes de entregar:** pon tu NIF donde pone `XXXXXXXXX` en la cabecera de `AntTspSec.c`.
