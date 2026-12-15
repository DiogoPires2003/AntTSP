# AntTSP

## Compilar

```bash
make
```

## Ejecutar con distinto número de hilos

Con 1 hilo:
```bash
./AntTspSec -c Ciudades/tsp50.txt -t 1
```

Con 2 hilos:
```bash
./AntTspSec -c Ciudades/tsp50.txt -t 2
```

Con 4 hilos:
```bash
./AntTspSec -c Ciudades/tsp50.txt -t 4
```

Con 8 hilos:
```bash
./AntTspSec -c Ciudades/tsp50.txt -t 8
```

## Parámetros

| Opción | Significado |
|---|---|
| `-c <fichero>` | Fichero de ciudades (p. ej. `Ciudades/tsp50.txt`) |
| `-s <fichero>` | Fichero donde guardar la solución |
| `-h <n>` | Número de hormigas |
| `-i <n>` | Número de iteraciones |
| `-t <n>` | Número de hilos |
