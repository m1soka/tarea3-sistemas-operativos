# Demostraciones reproducibles

Desde la raíz del proyecto en Linux, compila con `make`. Cada objetivo configura el disco mediante la entrada estándar y ejecuta la simulación con su reloj real. Las semillas fijas permiten repetir los tamaños de los archivos, los archivos escogidos y las posiciones consultadas.

| Comando | Disco (MB) | Bloque (KB) | Mín.–máx. (KB) | Semilla | Tiempo real medido en Linux | Motivo de fin |
|---|---:|---:|---:|---:|---:|---|
| `make demo-contigua` | 1 | 32 | 8–48 | 1 | 72,005 s | Espacio insuficiente en t=72 s |
| `make demo-enlazada` | 1 | 16 | 16–64 | 7 | 58,006 s | Espacio insuficiente en t=58 s |
| `make demo-indexada` | 1 | 16 | 8–48 | 1 | 58,006 s | Espacio insuficiente en t=58 s |
| `make demo-fragmentacion` | 1 | 32 | 8–55 | 7 | 44,006 s | Fragmentación externa en t=44 s |

El tiempo medido incluye el arranque del objetivo `make` con el ejecutable ya compilado. La primera creación ocurre a los 2 s. La eliminación y el acceso comienzan en t=30 s y se repiten en t=35 s, t=40 s y así sucesivamente. En t=30 s coinciden con una creación. Se elimina, se intenta crear y, si la creación tuvo éxito, se accede. El intento de asignación fallido detiene la simulación en ese mismo instante.

## Qué mirar en cada ejecución

- **Contigua.** En t=30 se elimina el archivo 11 y el archivo 15 reutiliza su bloque físico 13. El acceso de ese mismo instante lee una vez el bloque del archivo recién creado. El intento final necesita 2 bloques y quedan 0 libres.
- **Enlazada.** En t=30 se libera la cadena del archivo 5 y el archivo 15 reutiliza los bloques 10 a 13. Se consulta la posición 18.119 del archivo 6. Se llega al físico 15 con 2 lecturas. En t=42 aparece la cadena 13 → 51 → 52 → 53. El intento final necesita 3 bloques y quedan 2 libres.
- **Indexada.** En t=30 se liberan un índice y dos bloques de datos del archivo 11. El archivo 15 reutiliza el índice 31 y sus dos bloques. El primer acceso lee el índice 31 y después el bloque de datos 32. El intento final requiere 1 bloque de datos y 1 índice, con 1 bloque libre.
- **Fragmentación.** En t=40 se libera el bloque 6. Tras la creación de t=42, quedan dos bloques libres separados, 6 y 31. En t=44 el nuevo archivo necesita 2 bloques. El mayor tramo libre mide 1 bloque y el resumen registra 50,00 % de fragmentación externa.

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
