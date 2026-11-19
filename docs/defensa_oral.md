# Defensa oral · Tarea 3 de Sistemas Operativos

Universidad Diego Portales · Simulación de asignación de archivos · Santiago, noviembre de 2026

El simulador modela un disco dividido en bloques. Crea archivos de tamaño aleatorio, elimina archivos activos, localiza bytes lógicos y mide cuánto espacio queda y cuántos accesos hacen falta. El ejercicio compara los mismos conceptos bajo asignación contigua, enlazada e indexada.

## A. Conceptos desde cero

### Disco lógico, bloques y archivos

Un **disco lógico** es un espacio de almacenamiento que se presenta como una secuencia de posiciones numeradas. Aquí se representa en memoria con un mapa de bloques. Un disco configurado con 6 bloques tiene posiciones físicas de `0` a `5`.

Un **bloque** es la unidad fija que se reserva o se libera. Con bloques de 1 KB, cada posición del mapa representa 1.024 bytes. Asignar un archivo consiste en reservar suficientes bloques para guardar sus bytes y sus metadatos de localización, cuando el mecanismo los requiere. Al eliminarlo, se devuelven sus bloques a la lista de posiciones disponibles del mapa.

Una **dirección lógica** identifica un byte dentro de un archivo. La dirección `1.300` pide el byte de desplazamiento `1.300` desde el comienzo del archivo y solo vale cuando el tamaño supera `1.300`. Una **dirección física simulada** indica la posición de disco que contiene ese byte y su desplazamiento dentro de la zona de datos del bloque. Se numeran desde cero el byte, el bloque lógico y el bloque físico.

### Cómo localiza los datos cada mecanismo

Ejemplo con un archivo de **1.500 bytes**, bloques de **1.024 bytes** y las ubicaciones de ejemplo que aparecen abajo. El byte pedido está en la posición lógica **1.300**.

| Mecanismo | Dibujo de bloques | Traducción y costo |
|---|---|---|
| Contigua | `inicio 3 → [3 dato 0][4 dato 1]` | Cada bloque lleva 1.024 bytes de datos. `1.300 ÷ 1.024` da bloque lógico 1 y resto 276. Se lee el bloque físico `3 + 1 = 4` en **1 acceso**. |
| Enlazada | `inicio 2 → [2 dato 0 y sig. 7] → [7 dato 1 y fin]` | Cada bloque lleva 1.020 bytes útiles. `1.300 ÷ 1.020` da bloque lógico 1 y resto 280. Se lee el bloque 2 para seguir el puntero y después el 7 en **2 accesos**. |
| Indexada | `inicio 1 → [1 índice con refs. 4, 7] → [4 dato 0] y [7 dato 1]` | Cada bloque de datos lleva 1.024 bytes. `1.300 ÷ 1.024` da bloque lógico 1 y resto 276. Se lee el índice 1 y luego el bloque de datos 7 en **2 accesos**. |

En la **asignación contigua**, cada archivo ocupa un solo tramo. El simulador usa *First Fit*. Recorre el mapa desde el bloque 0 y toma el primer tramo libre que alcanza. Basta conocer el bloque inicial y cuántos bloques de datos se reservaron.

En la **asignación enlazada**, cada bloque del archivo contiene una referencia a su sucesor. Un **puntero** es aquí una dirección de bloque representada con 4 bytes. El valor `UINT32_MAX` marca el final. Esta referencia se modela por separado del contenido simulado y reduce la capacidad de datos de cada bloque enlazado. Se puede ocupar cualquier bloque libre y el acceso al bloque lógico `j` recorre `j + 1` bloques de datos, contando el destino.

En la **asignación indexada**, un **bloque índice** guarda referencias a bloques de datos. También reserva una posición para el puntero al siguiente índice. Esa cadena amplía la capacidad por archivo cuando se llenan las referencias del primer índice. El acceso recorre solo los índices anteriores al destino, lee el índice que contiene la referencia y después el bloque de datos apuntado. Cada índice cuenta como bloque ocupado.

### Fragmentación externa e interna

La **fragmentación externa** mide cómo se reparte el espacio libre entre tramos. En el mapa `[L][L][X][L][X][L]`, `L` significa libre y `X`, ocupado. Hay 4 bloques libres, pero el tramo libre más largo tiene 2. Un archivo contiguo de 3 bloques falla por fragmentación externa aunque 3 sea menor que 4. La métrica del programa da `(4 − 2) / 4 × 100 = 50 %`. La misma geometría se mide en los tres modos. El mecanismo contiguo es el que requiere un tramo libre continuo.

La **fragmentación interna** son bytes sin usar dentro de bloques ya reservados, por ejemplo, si un archivo de 1.500 bytes ocupa 2 bloques de datos de 1.024 bytes, quedan `2 × 1.024 − 1.500 = 548` bytes útiles sin llenar. En modo enlazado, se calcula con la capacidad útil `1.020`, por lo que quedan `2 × 1.020 − 1.500 = 540` bytes útiles sin llenar. Los 8 bytes de punteros corresponden a metadatos. En el modo indexado, los bloques índice son espacio de metadatos que se contabiliza por separado. La holgura que muestra el programa corresponde a la zona de datos. Un bloque índice puede tener entradas sin usar, especialmente el último de un archivo.

## B. Cómo funciona el código

### Mapa de archivos y responsabilidades

| Archivo | Funciones o tipos que conviene ubicar | Qué hace |
|---|---|---|
| `src/main.c` | `main`, `setvbuf` | Hace visible cada línea de salida a medida que ocurre. Pasa los argumentos y la entrada estándar a `config_read` e inicia `simulator_run` si la configuración es válida. |
| `src/config.c` | `config_read`, `parse_decimal`, `prompt_positive`, `validate_dimensions` | Lee las cinco líneas, interpreta `--seed`, `--fast` y `--help`, valida valores y convierte a bytes. Con semilla automática, usa `CLOCK_REALTIME` y el identificador del proceso. |
| `include/config.h` | `Config`, `ConfigResult`, `CONFIG_MAX_BLOCKS` | Expone parámetros originales y convertidos, método, semilla y modo de ejecución. Fija el límite de un millón de bloques. |
| `src/disk.c` | `disk_create`, `disk_add_file`, `disk_remove_file`, `disk_resolve`, `disk_stats`, `disk_destroy` | Implementa el mapa, administra descriptores, asigna y libera bloques, traduce accesos y produce las métricas de ocupación. |
| `include/disk.h` | `Disk`, `DiskFile`, `DiskRequirements`, `DiskBlockInfo`, `DiskAccess`, `DiskStats`, `BlockIndex`, `BlockKind`, `DiskResult`, `Allocation` | Define la interfaz con la que la simulación y las pruebas operan sobre el disco. Declara el tamaño de referencia `DISK_POINTER_BYTES` y el valor de fin `DISK_NO_BLOCK`. |
| `src/simulator.c` | `simulator_run`, `wait_for_event`, `create_file`, `delete_file`, `access_file`, `show_status`, `show_summary` | Mantiene el calendario, decide qué archivos y bytes usar, llama al disco y presenta las operaciones y el resumen. |
| `include/simulator.h` | `simulator_run` | Declara el punto de entrada del simulador con una configuración validada. |
| `tests/test_disk.c` | `check_map`, `test_indexed_chain_and_metadata`, `disk_check_invariants` | Ejercita las reservas, traducciones, liberaciones e invariantes del núcleo con entradas controladas. |

Este reparto permite probar los mecanismos de asignación con entradas exactas y sin esperar al reloj. La simulación puede cambiar el modo de espera y la presentación conservando el mismo código de almacenamiento.

### El disco y el registro de archivos

- `Disk` mantiene tamaño de bloque, mecanismo, mapa `blocks`, arreglo de archivos activos `files`, primer bloque libre `first_free` y contadores. La representación concreta de `Disk` es privada de `src/disk.c`.
- Cada `Block` contiene `DiskBlockInfo` con propietario, tipo y sucesor. En un índice, además hay una porción del arreglo de referencias y una cuenta de entradas válidas. El identificador de un archivo pertenece al descriptor y sus bloques lo copian como propietario. Un bloque libre tiene propietario 0.
- Cada `FileRecord` tiene un `DiskFile` y, si es indexado, un arreglo dinámico de referencias `index_entries`. Los índices del mapa apuntan a distintas partes del mismo arreglo. Así se guardan solo las entradas utilizadas y cada bloque índice sigue teniendo ubicación, límite y sucesor propios dentro del disco simulado.
- `DiskFile` guarda `id`, `size_bytes`, `first_block`, `data_blocks` e `index_blocks`. El significado de `first_block` depende del mecanismo. Es el primer dato en contigua y enlazada y el primer índice en indexada.
- `Simulation` agrupa el disco, configuración, estado pseudoaleatorio, archivos creados y eliminados, consultas exitosas, lecturas acumuladas y fragmentación máxima observada.

### Crear, liberar y localizar

1. **Calcular la reserva.** `disk_requirements` usa `disk_payload_per_block`, `disk_index_capacity` y `ceiling_divide`. `disk_add_file` compara por separado los requisitos de datos e índices contra los libres restantes. Si el total hace inviable la solicitud, devuelve `DISK_NO_SPACE`.
2. **Elegir ubicaciones.** En contigua, `find_first_fit` busca el primer tramo apto y `allocate_contiguous` marca sus bloques. Si el total libre alcanza pero falta un tramo apto, se devuelve `DISK_FRAGMENTED`. En enlazada, `allocate_linked` forma la cadena de datos. En indexada, `allocate_indexed` toma el primer índice y sus datos, luego el próximo índice y sus datos hasta completar la reserva. Enlazada e indexada obtienen siempre el bloque libre de menor número mediante `take_free_block`.
3. **Confirmar.** Se obtiene espacio en memoria para el descriptor y sus referencias antes de modificar el mapa. Cuando la reserva está preparada, se actualizan `last_id`, los contadores y el arreglo de archivos. El ID aumenta con cada archivo creado y se conserva aunque el descriptor cambie de posición.
4. **Liberar.** `disk_remove_file` invoca `release_file_blocks`. En contigua recorre el tramo. En enlazada sigue la cadena, guardando el siguiente bloque antes de liberar el actual. En indexada libera las referencias de cada índice y luego ese índice. Elimina el arreglo de referencias en memoria y actualiza contadores. Para mantener el arreglo compacto, mueve el último descriptor activo al hueco del que salió.
5. **Resolver.** `disk_resolve` verifica el rango del byte y calcula bloque lógico y desplazamiento. Para contigua suma el inicio. Para enlazada usa `follow_chain` sobre bloques de datos. Para indexada sigue los índices y usa `disk_index_entry` para encontrar el dato. `follow_chain` valida tipo y propietario en cada paso y exige referencias crecientes, coherentes con la política que siempre toma el libre de menor número. Esto impide ciclos en los recorridos. El bloque final debe ser de datos y pertenecer al archivo.

### Tiempo y aleatoriedad

`simulator_run` comienza con `next_create = 2` y `next_maintenance = 30`. Toma el menor de los dos plazos. Siempre que ambos vencen, `delete_file` ocurre antes de `create_file` y `access_file` al final. La primera eliminación y el primer acceso están programados a los 30 segundos, cuando también vence una creación. Si esa creación u otra posterior falla, el bucle termina en ese punto, incluso si había una consulta programada para el mismo segundo. Los plazos de eliminación y acceso siguen en 35, 40 y cada 5 segundos. La creación conserva su intervalo de 2 segundos.

`wait_for_event` suma el plazo al inicio tomado con `CLOCK_MONOTONIC` y llama a `clock_nanosleep` con `TIMER_ABSTIME`. Si recibe `EINTR`, repite la espera con el mismo destino. `--fast` salta esa espera y toma las mismas decisiones en los mismos tiempos simulados. El límite normal de la simulación lo marca una creación fallida por capacidad o fragmentación. Una falla del entorno, por ejemplo durante una reserva de memoria, se informa por separado.

`next_random` implementa SplitMix64. `random_below` descarta un grupo de valores para evitar el sesgo que causaría aplicar el resto directamente. `create_file` genera un tamaño entero en KB dentro del rango inclusivo y lo convierte a bytes. `delete_file` y `access_file` eligen un descriptor entre los activos de manera uniforme. La consulta elige también un byte uniforme desde 0 hasta `size_bytes − 1`.

### Validaciones, memoria y estadísticas

- Las entradas deben ser decimales enteras. Los cinco valores de la configuración deben ser positivos y el método debe estar entre 1 y 3. El mínimo de archivo puede igualar al máximo. Se acepta una semilla explícita de 0, que sigue siendo una semilla válida de 64 bits.
- El analizador limita la conversión decimal y el paso a bytes. Se requiere al menos un bloque completo, o dos en indexada para índice y datos. Se limita el mapa a 1.000.000 de bloques. Un tamaño de archivo representable puede exceder la capacidad y dar lugar a una terminación normal cuando se intenta crearlo. El resto de una división de disco por tamaño de bloque se informa aparte.
- `disk_create` usa memoria dinámica para representar los bloques del disco. `reserve_file_slot` amplía el arreglo de descriptores con `realloc`. `disk_destroy` libera las referencias indexadas de los archivos activos, el arreglo de descriptores, el mapa y el disco. El modelo conserva metadata y tamaños de archivo en memoria. El contenido en bytes es simulado.
- `disk_stats` cuenta tramos libres y conserva su longitud máxima. También obtiene libres, ocupados, bloques por tipo, bytes de datos útiles, bytes en campos de punteros reservados y holgura de datos. `show_status` presenta este estado después de cada creación y eliminación exitosa y actualiza la máxima fragmentación observada. La vista previa resume el mapa, ubicaciones y tabla en configuraciones grandes, mientras el disco conserva la información completa.
- `show_summary` utiliza esos datos y los contadores de la simulación para informar el motivo, el tiempo, la utilización y el promedio de lecturas, entre otros valores. La identidad que conviene comprobar en la salida es `creados − eliminados = activos`, y en el mapa `datos + índices = ocupados` y `ocupados + libres = total`.

### Seguir una ejecución reproducible

`make demo-fragmentacion` usa 1 MB de disco, bloques de 32 KB, tamaños de 8 a 55 KB y semilla 7. Estos son los valores del escenario reproducido durante las pruebas.

| Tiempo simulado | Lo que muestra la consola | Cómo explicarlo |
|---|---|---|
| 30 s | Se elimina el archivo 5 y se libera el bloque 6. Quedan 11 bloques libres, con un tramo máximo de 10. | El bloque 6 queda separado del último tramo libre. La fragmentación sube a `100 × (11 − 10) / 11 ≈ 9,09 %`. |
| 30 s | El archivo 15 se crea en el bloque 6. | *First Fit* reutiliza el bloque recién liberado. Los 10 bloques libres quedan en un solo tramo y la fragmentación vuelve a 0 %. |
| 30 s | El archivo 6 pide la posición 28.359. Aparece bloque lógico 0, bloque físico 7, desplazamiento 28.359 y 1 acceso. | El bloque admite 32.768 bytes. Al dividir `28.359 ÷ 32.768`, el cociente es 0 y el resto es 28.359. Como el archivo parte en 7, `7 + 0 = 7`. |
| 44 s | `FIN` indica que se requieren 2 bloques, hay 2 libres y el tramo mayor mide 1. | La creación necesita continuidad. Los 2 bloques disponibles están separados y la métrica final da 50 %. |

## C. Fórmulas y ejercicios resueltos

Las unidades de entrada se llaman MB y KB. El programa interpreta 1 MB como 1.024 KB y 1 KB como 1.024 bytes. Las divisiones de índices se hacen con enteros. En estos ejercicios, `B` es el tamaño físico del bloque en bytes, `P = 4` el tamaño del puntero, `F` el tamaño del archivo en bytes, `D` la cantidad de bloques de datos e `I` la cantidad de bloques índice.

| Qué se calcula | Fórmula y cuándo se usa | Ejercicio resuelto |
|---|---|---|
| Unidad del disco | `KB = MB × 1.024`. `bytes = KB × 1.024`. Se usa al leer la capacidad y los tamaños. | 1. Un disco de 3 MB tiene `3 × 1.024 = 3.072 KB`. 2. En bytes tiene `3.072 × 1.024 = 3.145.728`. 3. Un bloque de 4 KB tiene `4 × 1.024 = 4.096 bytes`. |
| Bloques totales y remanente | `N = piso(bytesDisco / B)`. `remanente = bytesDisco mod B`. Se usa al inicializar el mapa. | 1. Un disco de 1 MB tiene 1.024 KB. 2. Con bloques de 3 KB, `1.024 ÷ 3` da 341 bloques completos y 1 KB de remanente. 3. Solo las posiciones `0` a `340` forman parte del mapa. |
| Capacidad útil por bloque de datos | `U = B` en contigua e indexada. `U = B − P` en enlazada. Se usa al calcular bloques y ubicar bytes. | 1. Con `B = 1.024`, contigua e indexada admiten 1.024 bytes por bloque de datos. 2. En enlazada se reserva un puntero. 3. Quedan `1.024 − 4 = 1.020` bytes útiles. |
| Bloques de datos | `D = techo(F / U)`, equivalente a `F / U + (F mod U ≠ 0)`. Se usa antes de reservar. | 1. Sea `F = 2.048`. 2. Contigua e indexada necesitan `2.048 ÷ 1.024 = 2` bloques de datos. 3. Enlazada tiene cociente 2 y resto 8 con `U = 1.020`. Necesita 3 bloques. |
| Punteros enlazados | `bytesPunteros = D × P`. Cada bloque de la cadena reserva un campo, incluso el último. | 1. El archivo anterior usa `D = 3`. 2. Cada bloque reserva 4 bytes. 3. El costo es `3 × 4 = 12 bytes`, incluido el campo que marca el fin. |
| Capacidad de un índice | `C = piso(B / P) − 1`. Se usa para conocer cuántas referencias a datos caben en un índice. | 1. Con `B = 1.024` y `P = 4`, hay 256 posiciones de 4 bytes. 2. Se reserva una para encadenar índices. 3. Un índice admite 255 referencias a datos. |
| Bloques índice, costo y total | `I = techo(D / C)` y `total = D + I`. El espacio de los índices es `I × B`. Las referencias a datos ocupan `D × P` y los campos de encadenamiento, `I × P`, dentro de esos bloques. | 1. Con 256 bloques de datos y `C = 255`, se necesitan 2 índices. 2. Se reservan 258 bloques. 3. Los índices ocupan 2.048 bytes. Entre ambos contienen 1.024 bytes de referencias a datos y 8 bytes en campos para encadenamiento. |
| Bloque lógico | `j = piso(x / U)` para un byte `x` con `0 ≤ x < F`. Se usa al traducir la dirección. | 1. Enlazada, `U = 1.020`. 2. Para `x = 2.043`, la división da cociente 2. 3. Se busca el tercero de los bloques porque se empieza a contar en 0. |
| Desplazamiento en el bloque | `d = x mod U`. Indica el número de bytes desde el inicio de la zona de datos del bloque. | 1. Con los datos anteriores, `2 × 1.020 = 2.040`. 2. `2.043 − 2.040 = 3`. 3. El byte está en el desplazamiento 3. |
| Ubicación física contigua | `físico = inicio + j`. Se aplica cuando el archivo ocupa un tramo consecutivo. | 1. Un archivo empieza en el bloque físico 12. 2. Para el bloque lógico 2 se suma `12 + 2`. 3. Se lee el bloque 14. |
| Ubicación física enlazada | Se sigue el puntero `j` veces desde el bloque de la cabeza. | 1. La cadena es `4 → 9 → 11 → fin`. 2. Para `j = 2`, se sigue `4 → 9` y `9 → 11`. 3. El bloque físico destino es 11. |
| Ubicación física indexada | `grupo = piso(j / C)` y `entrada = j mod C`. Se siguen `grupo` enlaces entre índices y se consulta la entrada. | 1. Para `x = 261.125` con `B = 1.024`, `j = 255` y `d = 5`. 2. Con `C = 255`, `grupo = 1` y `entrada = 0`. 3. Se lee el segundo índice. Si su entrada 0 contiene 900, el bloque físico es 900. |
| Cantidad de accesos | Contigua `1`. Enlazada `j + 1`. Indexada `grupo + 2`. En todos se incluye la lectura del dato final. | 1. El tramo que contiene al bloque físico 14 requiere 1 lectura. 2. La cadena `4 → 9 → 11` requiere leer los 3 bloques. 3. El ejemplo indexado requiere leer el primer índice, el segundo y el dato. Son 3 lecturas. |
| Utilización del disco | `ocupados = N − libres`. `utilización = 100 × ocupados / N`. Se incluyen los índices ocupados. | 1. Con `N = 20` y 8 libres, hay `20 − 8 = 12` ocupados. 2. `12 / 20 = 0,6`. 3. La utilización es `60 %`. |
| Fragmentación externa | `100 × (libres − mayorTramo) / libres` si hay bloques libres. Si hay 0 libres se presenta 0 %. | 1. Si los tramos libres son de 4, 3 y 1, hay `4 + 3 + 1 = 8` libres. 2. El mayor tramo mide 4. 3. `100 × (8 − 4) / 8 = 50 %`. Una asignación contigua de 5 falla por fragmentación. |
| Promedio de accesos | `sumaAccesos / consultasExitosas`. Con cero consultas exitosas, se informa promedio 0. | 1. Tres consultas cuestan 1, 3 y 2 lecturas. 2. La suma es 6. 3. `6 / 3 = 2` lecturas por consulta. |

**Otro ejemplo de espacio necesario.** Un archivo de 1 KB en bloques de 1 KB ocupa 1 bloque contiguo, 2 bloques enlazados o 2 bloques indexados. En enlazada, el primer bloque deja 4 bytes de datos para el segundo. En indexada, un bloque contiene los datos y el otro aloja la referencia.

## D. Preguntas de interrogación

### Básicas

#### 1. ¿Qué representa un bloque en este programa?

**Respuesta corta.** Una unidad fija de reserva del disco lógico.

**Explicación.** Cada posición del mapa representa un bloque físico del disco simulado y conserva la información necesaria para saber si está libre o asignado. Ejemplo, un disco de 1 MB dividido en bloques de 64 KB contiene 16 posiciones.

#### 2. ¿Qué significa asignar un archivo?

**Respuesta corta.** Reservar y registrar sus bloques de datos y sus metadatos.

**Explicación.** Se calcula el espacio requerido en el mecanismo seleccionado y se actualiza el mapa de propietarios y la información del archivo. En asignación indexada, la reserva incluye al menos un bloque índice para un archivo válido.

#### 3. ¿Qué exige el mecanismo contiguo?

**Respuesta corta.** Un tramo libre de suficientes bloques consecutivos.

**Explicación.** Al fijar una ubicación inicial, todos los bloques siguientes del archivo están en posiciones físicas consecutivas. Por ejemplo, al reservar tres bloques desde el 7 se ocupan 7, 8 y 9.

#### 4. ¿Dónde está la información de ubicación en la asignación enlazada?

**Respuesta corta.** En el bloque inicial y en el puntero siguiente de cada bloque.

**Explicación.** La información del archivo indica la cabeza de la cadena. Desde ahí, cada bloque lleva al siguiente. En `2 → 6 → 9`, el bloque físico 6 contiene el bloque lógico 1.

#### 5. ¿Qué contiene un índice?

**Respuesta corta.** Referencias a bloques de datos y un enlace al índice siguiente.

**Explicación.** Al igual que cualquier bloque ocupado, el índice tiene una dirección dentro del disco. Su contenido se interpreta como direcciones. Con bloques de 1.024 bytes y referencias de 4 bytes, un índice admite 255 referencias a datos y reserva un campo para encadenamiento.

#### 6. ¿Qué distingue una posición lógica de una física?

**Respuesta corta.** La lógica se mide dentro del archivo. La física identifica dónde está el dato en el disco.

**Explicación.** El byte lógico se divide entre la capacidad útil de un bloque. El cociente identifica el bloque lógico y el resto indica el desplazamiento. El mecanismo traduce después ese bloque lógico al físico.

### Intermedias

#### 7. ¿Por qué un archivo de 1 KB puede necesitar dos bloques enlazados de 1 KB?

**Respuesta corta.** El puntero reduce la capacidad útil de cada bloque a 1.020 bytes.

**Explicación.** El archivo tiene 1.024 bytes. El primer bloque guarda 1.020 datos y 4 bytes de puntero. Los 4 bytes de datos restantes requieren otro bloque. El campo de puntero se reserva entero en cada bloque de la cadena. El último guarda el valor de fin.

#### 8. ¿Cuánto cuesta leer el primer bloque de un archivo?

**Respuesta corta.** Una lectura en contigua o enlazada y dos en indexada.

**Explicación.** La información del archivo ya indica el inicio. En contigua y enlazada ese inicio es el primer dato. En indexada es el índice, que debe leerse antes de acceder al primer dato.

#### 9. ¿Qué ocurre si un archivo indexado llena su primer índice?

**Respuesta corta.** Reserva un segundo índice y lo encadena al primero cuando necesita más referencias.

**Explicación.** Con capacidad de 255 entradas, el índice inicial cubre los bloques lógicos 0 a 254. El bloque lógico 255 corresponde a la entrada 0 del segundo índice y requiere tres lecturas contando el dato.

#### 10. ¿Qué pasa con los índices cuando se elimina un archivo?

**Respuesta corta.** Se liberan sus datos y sus índices.

**Explicación.** La reserva pertenece al archivo completo. Una vez eliminada su metadata, todo el espacio que tenía asignado vuelve al mapa libre y puede reutilizarlo una creación posterior.

#### 11. ¿Qué distingue fragmentación externa e interna?

**Respuesta corta.** La externa describe cómo se distribuyen los bloques libres. La interna mide espacio sin llenar dentro de una reserva.

**Explicación.** Cuatro bloques libres en dos tramos de dos pueden impedir una reserva contigua de tres. Por otra parte, el último bloque asignado a un archivo puede contener menos datos que su capacidad útil y generar fragmentación interna.

#### 12. ¿Por qué se cuenta también el bloque de datos en los accesos?

**Respuesta corta.** Ese bloque se debe leer para recuperar el byte solicitado.

**Explicación.** Las lecturas anteriores ayudan a localizar el dato. El simulador suma las lecturas necesarias dentro del disco lógico, incluida la final, y toma la información inicial del archivo de memoria.

### Avanzadas

#### 13. ¿Cómo distingues insuficiencia de espacio y fragmentación externa?

**Respuesta corta.** Primero comparo los bloques pedidos con todos los libres y luego, para contigua, con el tramo mayor.

**Explicación.** Si se piden 5 bloques y hay 4 libres, la insuficiencia es total. Si se piden 5 bloques contiguos, hay 7 libres y el tramo mayor mide 4, el problema es la distribución del espacio.

#### 14. ¿Puede fallar indexada en un caso que admite contigua?

**Respuesta corta.** Sí, por el costo de reservar los bloques índice.

**Explicación.** Con 3 bloques libres consecutivos y un archivo de 3 KB en bloques de 1 KB, contigua usa los 3 bloques. Indexada necesita 3 de datos y 1 índice, así que falta espacio.

#### 15. ¿Cómo evita el índice encadenado recorrer todos los bloques de datos?

**Respuesta corta.** La división localiza el grupo y la referencia se consulta dentro de ese índice.

**Explicación.** Se camina por el encadenamiento de bloques índice hasta el grupo calculado. Con `j = 300` y `C = 255`, se recorre un enlace entre índices, se consulta la entrada 45 y se lee el dato.

#### 16. ¿Cómo se mide el promedio de accesos de una ejecución?

**Respuesta corta.** Se dividen las lecturas acumuladas por las consultas exitosas.

**Explicación.** Si se realizaron accesos de costo 2, 2 y 5, se reportan 3 consultas y un promedio de 3. El costo de crear o eliminar archivos queda fuera de la cuenta.

#### 17. ¿Qué costo de tiempo tiene la ubicación de un dato en cada mecanismo?

**Respuesta corta.** Contigua tiene costo constante. Enlazada crece con el bloque lógico. Indexada encadenada crece con el número de índices recorridos.

**Explicación.** En contigua hay una suma. En enlazada se atraviesan `j` enlaces de datos. En indexada, `piso(j / C)` saltos llevan al índice correcto y permiten leer el dato con su entrada.

#### 18. ¿Por qué la utilización puede ser alta aunque haya relativamente pocos bytes de archivos?

**Respuesta corta.** La utilización cuenta bloques ocupados completos, incluidos índices.

**Explicación.** Un bloque parcialmente lleno ya aparece reservado en el mapa. Además, en asignación indexada se ocupan bloques enteros por índices y en asignación enlazada se gasta parte de cada bloque en un puntero.

### Sobre el código

#### 19. ¿Qué guarda `DiskFile` y por qué tiene un identificador?

**Respuesta corta.** Guarda el ID, tamaño, bloque inicial y cantidad de bloques de datos e índices.

**Explicación.** El identificador permite asociar el archivo a los bloques del mapa. El bloque inicial abre el tramo, la cadena de datos o la cadena de índices, según el mecanismo. La posición del descriptor en el arreglo de archivos puede cambiar al eliminar otro archivo.

#### 20. ¿En qué se diferencian `disk_requirements` y `disk_add_file`?

**Respuesta corta.** La primera calcula la necesidad de espacio. La segunda realiza la reserva de un archivo.

**Explicación.** `disk_requirements` toma tamaño en bytes, mecanismo y tamaño de bloque, y entrega bloques de datos e índices. `disk_add_file` contrasta esa necesidad con el estado del disco, elige ubicaciones y registra el archivo si se puede asignar.

#### 21. ¿Qué recibe y qué entrega `disk_resolve`?

**Respuesta corta.** Recibe disco, posición del descriptor y byte lógico. Entrega un `DiskAccess` cuando logra resolverlo.

**Explicación.** `DiskAccess` contiene bloque lógico, bloque físico, desplazamiento y cantidad de accesos. El programa puede mostrar esos cuatro valores en un evento de consulta.

#### 22. ¿Cómo verifica el programa las conversiones antes de multiplicar?

**Respuesta corta.** Compara el número con el máximo de 64 bits dividido entre el factor.

**Explicación.** Si un tamaño en KB supera `UINT64_MAX / 1024`, la multiplicación por 1.024 desbordaría. `validate_dimensions` aplica ese criterio antes de convertir. El analizador decimal `parse_decimal` también comprueba cada paso de la construcción del entero.

#### 23. ¿Qué mide `disk_stats`?

**Respuesta corta.** Calcula la geometría libre a partir del mapa y reúne métricas de ocupación.

**Explicación.** Al recorrer el mapa, cuenta tramos libres y conserva la longitud del mayor. La ocupación distingue bloques de datos, bloques índice y bytes de archivos, punteros y relleno. La capa de simulación agrega cuántos eventos ocurrieron y el costo de las consultas.

#### 24. ¿Qué revisan las invariantes del disco?

**Respuesta corta.** Verifican que mapa, estructuras y contadores describan las mismas reservas.

**Explicación.** `disk_check_invariants` permite probar la relación entre bloques ocupados, metadatos y archivos. Un bloque asignado debe pertenecer al descriptor esperado. Una dirección repetida o una cadena inválida rompería la correspondencia.

### Casos límite

#### 25. ¿Cuál es la última posición lógica válida?

**Respuesta corta.** `F − 1` en un archivo de `F` bytes.

**Explicación.** La cuenta empieza en cero. En un archivo de 1.024 bytes, `1.023` cae dentro del archivo y `1.024` es el primer valor fuera de rango.

#### 26. ¿Qué sucede si el disco está lleno?

**Respuesta corta.** Una nueva creación de tamaño positivo termina la simulación por espacio insuficiente, salvo que una eliminación anterior ya haya liberado bloques suficientes.

**Explicación.** El mecanismo necesita al menos un bloque disponible para el archivo. Si el mapa sigue lleno en el momento de la creación, devuelve insuficiencia. La métrica de fragmentación vale 0 % en ese estado por convención, junto a 100 % de utilización y 0 libres.

#### 27. ¿Cómo manejas un disco con remanente al dividir por el tamaño de bloque?

**Respuesta corta.** Se simulan los bloques completos y se informa el resto.

**Explicación.** Con 1 MB de disco y 3 KB por bloque, hay 341 bloques completos y 1 KB fuera del mapa. El remanente queda fuera de las reservas porque el modelo trabaja con bloques completos.

#### 28. ¿Qué ocurre con una consulta o borrado si la tabla de archivos activos está vacía?

**Respuesta corta.** Se omite ese evento sobre archivos y se mantiene el calendario.

**Explicación.** Se comprueba primero cuántos descriptores existen. Si el número es cero, se informa que el evento quedó sin archivos y los contadores de consultas exitosas y eliminaciones se mantienen. Si coincide con una creación, el evento que se evalúe después puede observar el archivo recién creado.

#### 29. ¿Qué pasa si un archivo supera por sí solo lo que cabe en el disco?

**Respuesta corta.** La creación falla por espacio insuficiente si se selecciona ese tamaño.

**Explicación.** Un tamaño positivo que puede convertirse a bytes es un archivo válido para el intento. Por ejemplo, un disco de 1 MB tiene capacidad insuficiente para un archivo de 2 MB. El programa informa el resultado de la creación y muestra el resumen final.

#### 30. ¿Qué se informa si el primer archivo falla antes de la primera consulta?

**Respuesta corta.** Cero consultas y promedio 0, con el motivo de término.

**Explicación.** El primer intento ocurre en `t = 2 s`. El promedio tiene una condición explícita para cero consultas exitosas. El resumen también informa la ocupación, los archivos creados y eliminados, y la fragmentación del estado final.

### Decisiones de diseño

#### 31. ¿Por qué se usó un reloj monotónico?

**Respuesta corta.** Los plazos siguen el tiempo transcurrido de la simulación.

**Explicación.** Un ajuste del reloj calendario puede adelantar o atrasar la hora de pared. Las fechas absolutas de `CLOCK_MONOTONIC` permiten esperar al inicio más el tiempo objetivo de cada evento. Cada plazo conserva su referencia al mismo instante de inicio aunque una operación tarde en procesarse.

#### 32. ¿Cuándo arrancan los eventos y qué pasa si coinciden?

**Respuesta corta.** Se crea desde `t = 2 s`. La primera eliminación y el primer acceso se programan en `t = 30 s` y se repiten cada 5 segundos. Cuando coinciden, se borra, se crea y se consulta.

**Explicación.** El inicio se toma como `t = 0`. Al cumplirse 30 segundos se programa la primera eliminación y la primera consulta. Como `30` también es múltiplo de `2`, la creación puede reutilizar el espacio que acaba de liberar el borrado. La consulta elige entre los archivos que quedan después de la creación. Si la creación falla, la simulación concluye en ese punto.

#### 33. ¿Por qué el simulador usa un solo bucle de eventos?

**Respuesta corta.** El bucle permite ordenar y reproducir operaciones sobre un mismo mapa.

**Explicación.** Se elige el siguiente plazo y se ejecutan los eventos debidos en el orden documentado. Esto evita carreras entre borrados, creaciones y consultas. Una semilla fija y la misma entrada permiten repetir la secuencia de decisiones.

#### 34. ¿Por qué se fijaron punteros de 4 bytes?

**Respuesta corta.** Cuatro bytes bastan para representar las direcciones físicas simuladas y el valor de fin.

**Explicación.** `BlockIndex` es `uint32_t`, con `UINT32_MAX` reservado. La configuración limita el modelo a un millón de bloques. El tamaño se fija por el modelo y se aplica igual aunque la máquina que compila use punteros de C de 8 bytes.

#### 35. ¿Por qué usar *First Fit* en contigua?

**Respuesta corta.** Encuentra una reserva determinista con una búsqueda de izquierda a derecha.

**Explicación.** Si hay tramos de tamaños 6 y 4 en ese orden, una petición de 3 se coloca en el primero. El criterio deja huecos que se pueden reutilizar tras un borrado y permite observar la fragmentación sin introducir compactación.

#### 36. ¿Para qué sirve la semilla y qué cambia con `--fast`?

**Respuesta corta.** La semilla fija las decisiones aleatorias. `--fast` omite la espera real para las pruebas.

**Explicación.** Con parámetros y semilla iguales se repiten tamaños, elecciones de archivo y posiciones consultadas. El modo rápido mantiene los tiempos lógicos y el orden del calendario. Las demostraciones usan la espera real.

## E. Repaso de último minuto

**Indispensable.** El mapa empieza en 0 y distingue bloque libre, de datos e índice. Cada bloque ocupado tiene un propietario. El tamaño físico del bloque es `B`, el útil es `U`, y el puntero simulado ocupa 4 bytes. Los tamaños y el desplazamiento se expresan en bytes en el núcleo del programa.

| Mecanismo | Qué guarda y qué ofrece | Qué cuesta |
|---|---|---|
| Contigua | Inicio y longitud. Posición directa `inicio + j`. | Un acceso. Requiere un único tramo libre. |
| Enlazada | Cabeza y punteros. Usa huecos dispersos. | Capacidad `B − 4`. Lecturas `j + 1`. |
| Indexada | Inicio de la cadena índice. Consulta una entrada para saltar al dato. | `I = techo(D / C)` bloques extra. Lecturas `piso(j / C) + 2`. |

**Fórmulas esenciales.** `N = piso(bytesDisco / B)`. `D = techo(F / U)`. `C = piso(B / 4) − 1`. `j = piso(x / U)`. `d = x mod U`. Utilización `100 × ocupados / N`. Fragmentación externa `100 × (libres − mayorTramo) / libres`. Promedio `sumaAccesos / consultasExitosas`.

**Calendario.** Crear en `2, 4, 6, …`. Eliminar y acceder en `30, 35, 40, …`. En empate, eliminar → crear → acceder, hasta un fallo de creación.

**Preguntas trampa.**

- **¿El byte `F` es válido?** La última posición es `F − 1`.
- **¿Espacio libre total suficiente garantiza una creación?** En contigua también debe existir un tramo suficiente.
- **¿Fragmentación de 0 % significa espacio disponible?** Con disco lleno también se informa 0 % por convención.
- **¿Un bloque de datos de 1 KB guarda 1 KB de archivo enlazado?** Quedan 1.020 bytes para datos debido al puntero.
- **¿Indexada siempre toma dos lecturas?** Toma dos si el destino se ubica en el primer índice. Cada índice anterior añade una lectura.
- **¿Se cuentan las operaciones sobre metadatos residentes en memoria?** El conteo cubre lecturas de bloques del disco simulado, incluido el bloque de datos final.

**Para responder con la terminal delante.** Señala el tamaño y mecanismo en la configuración, el mapa o los bloques del archivo, el acceso físico junto al número de lecturas y la línea con el motivo de término. Usa los bloques mostrados para reconstruir la operación.
