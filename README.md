# Simulador de asignación de disco · Tarea 3 de Sistemas Operativos

Simulador en C17 de asignación contigua, enlazada e indexada sobre un disco lógico. El proyecto se compila y ejecuta en Linux con GCC, GNU Make y la biblioteca POSIX. Python 3 se usa en las pruebas de integración.

## Comparar las tres estrategias

Con GCC, Make y Python 3 instalados, ejecuta desde la raíz del proyecto

```sh
make test
for metodo in 1 2 3; do
  printf '1\n64\n%s\n1\n100\n' "$metodo" | ./simulador --fast --seed 77
done
```

Cada ejecución usa 16 bloques de 64 KB y archivos de 1 a 100 KB. Compara las ubicaciones y la cantidad de bloques de índice. El [simulador](src/simulator.c) organiza los eventos y el [modelo del disco](src/disk.c) resuelve la asignación. El tiempo simulado representa el calendario de eventos, sin medir el rendimiento de un disco físico.

La prueba `test_seed_boundaries_reproduce_events`, preparada con asistencia de IA, compara dos ejecuciones de cada estrategia con las semillas 0 y 2⁶⁴ − 1.

## Compilación y ejecución

Si faltan herramientas en Ubuntu o Debian, instálalas con APT.

```sh
sudo apt-get update
sudo apt-get install build-essential python3 unzip
```

Abre una terminal en el directorio del proyecto, compila y ejecuta.

```sh
make
./simulador
```

El programa solicita cinco enteros decimales, uno por línea.

| Entrada | Unidad o valor |
| --- | --- |
| Tamaño del disco | MB |
| Tamaño de bloque | KB |
| Mecanismo | 1 contigua, 2 enlazada, 3 indexada |
| Tamaño mínimo de archivo | KB |
| Tamaño máximo de archivo | KB |

Este comando reproduce un caso de uso normal con semilla fija.

```sh
printf '%s\n' 1 32 1 8 48 | ./simulador --seed 1
```

`--seed N` acepta cualquier entero decimal de 64 bits sin signo. Si se omite, el programa genera la semilla y la muestra al comenzar. `--help` lista las opciones. Las demostraciones vienen preparadas para ejecutarse con tiempos reales:

```sh
make demo-contigua
make demo-enlazada
make demo-indexada
make demo-fragmentacion
```

Consulta [los ejemplos y resultados esperados](docs/demo.md).

## Funcionamiento

La simulación registra el tipo, propietario y enlaces de cada bloque físico. Cada archivo posee un identificador, tamaño en bytes, bloque inicial y cantidad de bloques de datos e índices. El disco guarda metadatos de asignación en memoria. Los archivos simulados carecen de contenido materializado.

Usamos las unidades de entrada del enunciado con base binaria: 1 MB = 1.024 KB y 1 KB = 1.024 bytes. El disco contiene `⌊bytes_disco / B⌋` bloques completos de `B` bytes, numerados desde cero. El resto en bytes se informa al inicio y al final. Los tamaños aleatorios se eligen uniformemente en KB enteros en el rango cerrado indicado. La entrada valida signos, cero, caracteres no numéricos, fin de archivo, orden del rango y desbordamientos en las conversiones. La aplicación admite hasta 1.000.000 de bloques simulados para acotar el uso de memoria. Una geometría indexada requiere dos bloques como mínimo. Un rango válido puede producir una solicitud mayor que el disco: la creación falla en su instante programado, con la causa correspondiente.

| Mecanismo | Capacidad útil por bloque de datos | Reserva y localización |
| --- | --- | --- |
| Contigua | `B` bytes | First Fit encuentra el primer tramo consecutivo de longitud suficiente. Se lee una vez el bloque físico `inicio + L`. |
| Enlazada | `B − 4` bytes | Se toman los bloques libres de menor dirección. Cada uno reserva un puntero de 4 bytes, incluido el terminador. Seguir la cadena hasta el bloque lógico `L` cuesta `L + 1` lecturas. |
| Indexada | `B` bytes | Un índice guarda hasta `C = ⌊B / 4⌋ − 1` referencias de datos. Su último espacio de 4 bytes enlaza al siguiente índice o marca el fin. Para `L`, se ubica el grupo `⌊L / C⌋` y se consulta la entrada `L mod C`. El costo es `⌊L / C⌋ + 2` lecturas. |

Si un archivo tiene `S` bytes y la capacidad útil por bloque de datos es `U`, se requieren `D = ⌈S / U⌉` bloques de datos. En indexada se añaden `I = ⌈D / C⌉` bloques índice, por lo que el espacio reservado es `(D + I) × B` bytes. Con esta cadena de índices los archivos pueden superar la capacidad de un índice simple. El contador de bytes de punteros cuenta `4D` en enlazada y `4(D + I)` en indexada (una referencia por dato y un enlace por índice). Cada bloque índice ocupa el bloque completo, incluidas sus entradas libres.

Una solicitud de acceso entrega una posición lógica de byte `p` entre 0 y `S − 1`. El bloque lógico es `L = ⌊p / U⌋` y el desplazamiento en los datos del bloque es `p mod U`. Se cuentan las lecturas de los bloques índice o intermedios y del bloque de datos final. El descriptor del archivo se consulta en memoria.

### Calendario

El reloj monotónico empieza al terminar la configuración. Las creaciones se intentan en `t = 2, 4, 6, …`. La primera eliminación y el primer acceso se programan exactamente en `t = 30 s`, al cumplirse los primeros 30 segundos. Se repiten en `t = 35, 40, 45, …`. Cuando coinciden eventos, como en `t = 30`, se elimina, se intenta crear y se accede en ese orden. Ante una creación fallida la simulación termina en ese punto. Cada plazo se calcula respecto al instante inicial, evitando acumular la duración de los eventos en las esperas.

La eliminación escoge un archivo existente y libera todos sus bloques. El acceso escoge un archivo existente y un byte válido. Ambas selecciones se realizan al azar, por separado. Si el catálogo está vacío se registra el evento sin ejecutar una selección. El catálogo puede mover su último descriptor al liberar una entrada, por lo que conviene identificar cada archivo por su ID.

### Fragmentación y estadísticas

Si una solicitud supera el total de bloques libres, el motivo es **espacio insuficiente**. En contigua, si el total alcanza pero el tramo libre más largo no, el motivo es **fragmentación externa**. Enlazada e indexada pueden ocupar bloques separados si alcanzan los bloques libres totales, incluidos los de índice.

Con `F` bloques libres y `M` como longitud del mayor tramo libre, la fragmentación externa es `100 × (F − M) / F` cuando `F > 0`, y 0 % cuando `F = 0`. Se muestra después de cada cambio del mapa en los tres mecanismos. Las estadísticas incluyen la fragmentación al término, el máximo observado, la utilización `100 × ocupados / totales`, los archivos creados, eliminados y existentes, y el promedio `lecturas de bloques / accesos simulados`. Con cero accesos se informa promedio 0,00.

La holgura en bloques de datos suma los bytes útiles sobrantes de los últimos bloques de los archivos existentes. Es fragmentación interna. Las entradas libres de un índice siguen dentro de espacio ya reservado a metadatos. El mapa de consola muestra hasta 64 bloques, la tabla hasta 10 archivos y una cadena o índice hasta 12 referencias de datos. El modelo mantiene los datos completos.

## Código y pruebas

| Archivo | Responsabilidad |
| --- | --- |
| `src/main.c` | Lee la configuración y arranca la simulación. |
| `src/config.c`, `include/config.h` | Analizan y validan entradas, opciones, semilla y unidades. |
| `src/disk.c`, `include/disk.h` | Mantienen el disco y los archivos. Asignan, liberan, localizan, calculan métricas y verifican invariantes. |
| `src/simulator.c`, `include/simulator.h` | Gestionan reloj, eventos, selección pseudoaleatoria, consola y estadísticas acumuladas. |
| `tests/` | Pruebas del disco y del ejecutable. |
| `scripts/demo.sh` | Configuraciones de demostración con semilla fija y tiempos reales. |

```sh
make clean
make
make test
make sanitizers
```

`make test` ejecuta pruebas del modelo y del ejecutable, incluida una corrida en tiempo real. La opción `--fast` de pruebas conserva el calendario, omitiendo las esperas reales. El objetivo `make sanitizers` ejecuta las mismas pruebas con AddressSanitizer, detección de fugas y UndefinedBehaviorSanitizer.

La verificación de entrega en Linux con GCC 14.2.0 aprobó la compilación y los 6 grupos de pruebas en C y 11 de integración con `make test` y `make sanitizers`. Las cuatro demostraciones también se ejecutaron con reloj real. Los tiempos medidos y los eventos de referencia están en [docs/demo.md](docs/demo.md).

## Qué aprendí

Aprendí que contar bloques libres no basta para saber si un archivo cabe. La asignación contigua necesita un tramo seguido, mientras que la indexada reserva espacio para los índices. Usar la misma semilla permite comparar las estrategias con la misma secuencia de solicitudes.

El código propio se distribuye con [licencia MIT](LICENSE).
