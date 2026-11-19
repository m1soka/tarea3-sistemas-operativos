# Demostraciones reproducibles

Desde la raíz del proyecto en Linux, compila con `make`. Cada objetivo configura el disco mediante la entrada estándar y ejecuta la simulación con su reloj real. Las semillas fijas permiten repetir los tamaños de los archivos, los archivos escogidos y las posiciones consultadas.

| Comando | Disco (MB) | Bloque (KB) | Mín.–máx. (KB) | Semilla | Tiempo real medido en Linux | Motivo de fin |
|---|---:|---:|---:|---:|---:|---|
| `make demo-contigua` | 1 | 32 | 8–48 | 1 | 62,007 s | Espacio insuficiente en t=62 s |
| `make demo-enlazada` | 1 | 16 | 16–64 | 7 | 56,004 s | Espacio insuficiente en t=56 s |
| `make demo-indexada` | 1 | 16 | 8–48 | 1 | 54,006 s | Espacio insuficiente en t=54 s |
| `make demo-fragmentacion` | 1 | 32 | 8–55 | 7 | 46,016 s | Fragmentación externa en t=46 s |

El tiempo medido incluye el arranque del objetivo `make` con el ejecutable ya compilado. El calendario se mide desde que arranca la simulación de cada caso. La primera creación ocurre a los 2 s. La primera eliminación y el primer acceso ocurren a los 35 s, tras un período inicial de 30 s. Si coinciden los eventos, se elimina, se intenta crear y, si la creación tuvo éxito, se accede. El intento de asignación fallido detiene la simulación en ese mismo instante.

## Qué mirar en cada ejecución

- **Contigua.** En t=35 se elimina el archivo 2 y se libera el bloque físico 2. En t=36 el archivo 18 reutiliza ese bloque. El acceso en t=35 lee el físico 17 una vez. El intento final necesita 2 bloques y queda 1 libre.
- **Enlazada.** En t=35 se libera la cadena del archivo 11 y se consulta la posición 49.912 del archivo 6. Se llega al físico 17 con 4 lecturas. En t=36 se reutilizan 30 y 31, y en t=38 aparece la cadena 32 → 33 → 51. El intento final necesita 4 bloques y quedan 3 libres.
- **Indexada.** En t=35 se liberan un índice y dos bloques de datos del archivo 2. La siguiente creación reutiliza el índice 4 y apunta al bloque 5. El primer acceso lee el índice y después los datos, con 2 lecturas. El intento final requiere 3 bloques de datos y 1 índice, con 0 libres.
- **Fragmentación.** En t=45, la eliminación deja dos bloques libres separados, 23 y 31. En t=46 el nuevo archivo necesita 2 bloques. El mayor tramo libre mide 1 bloque y el resumen registra 50,00 % de fragmentación externa.

En las líneas `Mapa`, el punto representa un bloque libre, `D` uno de datos e `I` uno de índice. `Archivos [id:inicio/datos/indices]` muestra esos cuatro campos por cada archivo incluido en la vista. El resumen de disco de cada evento muestra bloques usados y libres, número de tramos libres, longitud del mayor y fragmentación externa. La vista abrevia mapas y asignaciones extensas con puntos suspensivos.

## Caso interactivo corto

Ejecuta `./simulador` y escribe estos cinco números, uno por línea, pulsando Enter después de cada valor.

| Pregunta | Valor |
|---|---:|
| Tamaño del disco (MB) | 1 |
| Tamaño de bloque (KB) | 256 |
| Mecanismo de asignación | 1 |
| Tamaño mínimo de archivo (KB) | 1024 |
| Tamaño máximo de archivo (KB) | 1024 |

El disco tiene cuatro bloques. A los 2 s, el primer archivo los ocupa todos. A los 4 s, el siguiente intento necesita cuatro bloques y encuentra cero libres. El resumen muestra un archivo creado, 100 % de utilización y cero consultas simuladas.

## Guía para grabar

El orden de grabación, los comandos y el guion que puedes leer están en [GUIA_VIDEO_PASO_A_PASO.docx](GUIA_VIDEO_PASO_A_PASO.docx) y [guion_video.md](guion_video.md).
