# Guía de video paso a paso

> Tarea 3 de Sistemas Operativos · Universidad Diego Portales

## Antes de grabar

1. Descarga el archivo `Tarea3_SO20262.zip`. En Ubuntu, abre en el gestor de archivos la carpeta donde quedó el ZIP. Haz clic derecho en un espacio libre y elige **Abrir en una terminal**.
2. Si te faltan GCC, Make o Unzip, instala los tres en Ubuntu con `sudo apt update` y luego `sudo apt install build-essential unzip`. Hazlo antes de grabar.
3. En la terminal abierta junto al ZIP, pega `unzip Tarea3_SO20262.zip` y después `cd tarea3-sistemas-operativos`. Extrae el ZIP una vez. Para otro ensayo, abre la terminal en la carpeta ya extraída.
4. Abre esta guía en otra pantalla, otro dispositivo o al costado. En la grabación comparte la terminal y deja visible la última parte de la salida. Deja habilitado el micrófono y haz una prueba breve con voz. Inicia la grabación definitiva al llegar a la primera fila.

**Duración prevista** 9:00. La suma medida en Linux para los cuatro objetivos y el caso interactivo fue 236,027 s. El resto del tiempo permite compilar, ingresar los parámetros y explicar la salida. Los minutos de la tabla corresponden al video. Las marcas `[t=…]` son segundos desde que arrancó cada simulación. Cuando una fila dice «Sigue la salida», deja el programa ejecutándose y lee la parte correspondiente.

### Inicio y ejecución normal

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 0:00–0:20 | Inicia la grabación en la carpeta del proyecto. | — | «Voy a mostrar un simulador de almacenamiento. Usa un mapa de bloques en memoria. Cada archivo es un registro con su tamaño, sus bloques y su ubicación en ese mapa». | La terminal abierta en `tarea3-sistemas-operativos`. |
| 0:20–0:45 | Limpia y compila. Pulsa Enter después de cada comando. | `make clean`<br>`make` | «Primero compilo con el Makefile en Linux. GCC usa el estándar C17. Al terminar la compilación queda listo el ejecutable simulador». | Comandos de compilación y vuelta al prompt. |
| 0:45–1:30 | Ejecuta el programa. Escribe un número por pregunta, en este orden, y pulsa Enter después de cada uno. | `./simulador`<br>`1`<br>`256`<br>`1`<br>`1024`<br>`1024` | «Ingreso un disco de un megabyte, bloques de 256 kilobytes y elijo la opción 1, contigua. Pongo 1.024 kilobytes como mínimo y máximo para que el ejemplo siempre genere el mismo tamaño. Son cuatro bloques. El primer archivo ocupa los cuatro y el segundo intento termina por espacio insuficiente». | En la entrada estándar aparecen cinco preguntas. Se crea el primer archivo a los 2 segundos y el intento de los 4 segundos termina. La salida final muestra 100 % de utilización. |

<!-- page -->

## Asignación contigua

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 1:30–1:32 | Lanza la primera demostración. | `make demo-contigua` | «Ahora uso asignación contigua con tamaños variables y semilla fija». | Disco de 1 MB, 32 KB por bloque, 32 bloques, rango de 8 a 48 KB y semilla 1. |
| 1:32–2:00 | Sigue las creaciones hasta el segundo 28. | — | «Cada dos segundos se intenta crear un archivo. El primero ocupa los bloques cero y uno. Mide 35.840 bytes y cada bloque admite 32.768. Divido y redondeo hacia arriba. Uso el primer tramo libre que alcance. En el mapa los puntos son bloques libres y la letra D marca datos. La tabla registra el identificador, inicio y bloques de cada archivo». | `[t=2s] CREACION` y `Ubicacion: datos [0..1]`. Después, creaciones a los 4, 6 y 8 s. |
| 2:00–2:12 | Al aparecer `[t=30s]`, sigue el orden de las tres líneas de evento. | — | «Ahora coinciden tres eventos. Sale el archivo once y libera el bloque 13. Se crea el archivo quince en ese mismo bloque y después se consulta ese archivo». | En t=30, `ELIMINACION archivo=11` con `inicio=13`, `CREACION archivo=15` en `[13..13]` y `ACCESO archivo=15`. |
| 2:12–2:42 | Sigue la salida. Lee la consulta de t=30 desde el historial si ya pasó. | — | «La consulta pide el byte 2.801, que cabe en el bloque lógico cero. Sumo ese cero al inicio 13 y leo el bloque físico 13 una vez. Los borrados y accesos empiezan en el segundo 30 y se repiten cada cinco. En el segundo 35 aparecen esos dos eventos y en el 40 vuelve a coincidir una creación». | El primer acceso muestra `logico=0 fisico=13 desplazamiento=2801 B accesos=1`. En t=35 aparecen eliminación y acceso. En t=40 vuelve a verse eliminación, creación y acceso. |
| 2:42–3:15 | Señala el mensaje de fin y recorre el resumen. | — | «El intento del segundo 72 necesita dos bloques y quedan cero. Los 32 bloques están ocupados y la utilización llega al cien por ciento. Se crearon 35 archivos, se eliminaron nueve y quedan 26. Nueve consultas suman nueve lecturas, así que el promedio es uno. El mayor valor de fragmentación observado fue veinte por ciento». | `FIN` con `requeridos=2 libres=0`. Resumen con 100,00 % de utilización, fragmentación final de 0,00 %, pico de 20,00 % y promedio de 1,00. |

<!-- page -->

## Asignación enlazada

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 3:15–3:17 | Inicia la segunda demostración. | `make demo-enlazada` | «Ahora cada bloque indica dónde sigue el archivo». | Disco de 1 MB, 16 KB por bloque, 64 bloques, rango de 16 a 64 KB y semilla 7. |
| 3:17–3:45 | Sigue la salida. Ubica la cadena del archivo 6 en t=12. | — | «El bloque mide 16.384 bytes y reservo cuatro para el puntero. Quedan 16.380 bytes de datos. Cada bloque indica el número físico del siguiente y el último marca el fin. Por eso un archivo de 16 kilobytes necesita dos bloques. El archivo seis ocupa cuatro, en el orden 14, 15, 16 y 17». | Flechas y `fin` en cada ubicación. En t=12, cadena `14 -> 15 -> 16 -> 17 -> fin`. |
| 3:45–4:13 | Mira el primer borrado, el acceso y la cadena que aparece en t=42. | — | «El archivo cinco sale y el quince reutiliza sus cuatro bloques. La primera consulta pide el segundo bloque del archivo seis. Para llegar leo los bloques 14 y 15. En el segundo 42 se ve una cadena que salta del bloque 13 al 51. Los enlaces permiten aprovechar bloques separados». | En t=30, `inicio=10`, `10 -> 11 -> 12 -> 13 -> fin`, `logico=1 fisico=15 accesos=2`. En t=42, `13 -> 51 -> 52 -> 53 -> fin`. |
| 4:13–5:00 | Señala el primer acceso en el historial y vuelve al resumen. | — | «Para ubicar el byte 18.119, divido por los 16.380 bytes útiles. Obtengo uno de cociente, el bloque lógico, y 1.739 de resto, el desplazamiento. En el otro acceso del segundo 35 se piden cuatro lecturas para llegar al cuarto bloque. El disco termina con 62 bloques ocupados y 248 bytes reservados en punteros. Las 16 lecturas para seis consultas dan 2,67 en promedio. El último intento pide tres bloques y quedan dos». | En t=30, `posicion=18119 B` y `desplazamiento=1739 B`. En t=35, `logico=3 fisico=46 accesos=4`. Al final `requeridos=3 libres=2` y `Promedio de accesos: 2.67`. |

<!-- page -->

## Asignación indexada

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 5:00–5:02 | Inicia la tercera demostración. | `make demo-indexada` | «Este mecanismo reserva bloques para los índices». | Disco de 1 MB, 16 KB por bloque, 64 bloques, rango de 8 a 48 KB y semilla 1. |
| 5:02–5:30 | Fíjate en el primer archivo y en las letras I y D. | — | «El primer archivo usa el índice cero y los bloques de datos uno, dos y tres. En un índice de 16.384 bytes caben 4.096 punteros de cuatro bytes. Una entrada conecta al índice siguiente si hace falta y las otras 4.095 pueden apuntar a datos. Los bloques de datos conservan toda su capacidad». | En t=2, `datos=3 indices=1` y `I0 -> [1, 2, 3]`. Las posiciones 0 a 3 se ven como `0I 1D 2D 3D`. |
| 5:30–5:58 | Sigue el primer borrado, la creación y el acceso. Fíjate en la ubicación de t=52. | — | «Borrar el archivo once libera un índice y dos bloques de datos. El archivo quince reutiliza ese espacio. Para su primera consulta, leo el índice 31 y después el bloque físico 32. Más adelante se ve un índice en el bloque 33 que apunta al bloque 58. Los datos pueden quedar lejos de su índice». | En t=30, `datos=2 indices=1`, `I31 -> [32, 33]` y `logico=0 fisico=32 accesos=2`. En t=52, `I33 -> [58]`. |
| 5:58–6:42 | Señala el fin, los índices y el promedio del resumen. | — | «En este ejemplo basta un índice por archivo. Por eso cada consulta lee dos bloques y el promedio es dos. Si el bloque lógico está en otro grupo, sigo el puntero al índice siguiente y sumo una lectura. En el resumen hay 41 bloques de datos y 22 bloques índice. Ambos se cuentan en la ocupación total. La creación final pide un bloque de datos y uno de índice, y queda un solo bloque libre». | En t=58, `FIN` con `requeridos=2 libres=1`. Resumen con 98,44 % de utilización, 22 índices, seis consultas y doce lecturas. |

<!-- page -->

## Fragmentación externa y cierre

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 6:42–7:12 | Ejecuta el caso de fragmentación. Durante las primeras creaciones, señala el mapa. | `make demo-fragmentacion` | «Vuelvo a contigua para mostrar otro motivo de término. Los puntos del mapa representan espacio libre. Cuando el espacio se divide en huecos, el mayor hueco indica cuántos bloques consecutivos quedan disponibles. La fragmentación indica qué porcentaje de bloques libres queda fuera del tramo mayor». | Disco de 1 MB, 32 KB por bloque, rango de 8 a 55 KB y semilla 7. En las primeras creaciones los bloques libres están en un solo tramo. |
| 7:12–7:26 | Mira el bloque 6 en el mapa a partir de t=40. | — | «En el segundo 30 se reutiliza el bloque seis. Diez segundos después vuelve a quedar libre. La creación del segundo 42 deja un bloque libre en cada tramo». | En t=40, `ELIMINACION archivo=15` con `inicio=6`. Después de crear en t=42, el mapa muestra libres 6 y 31, y el mayor tramo es 1. |
| 7:26–8:10 | Señala la línea de fin y la fragmentación final. | — | «En el segundo 44 se intenta crear un archivo que necesita dos bloques. Hay dos libres separados en dos tramos de un bloque. Esa es la condición de fragmentación externa. Un bloque libre de los dos está fuera del mayor tramo, así que el porcentaje es 50. En la primera demo contigua quedaban cero bloques libres y la solicitud era de dos. Esa vez la causa fue espacio insuficiente». | `FIN motivo=fragmentacion externa` con `requeridos=2 libres=2 mayor_tramo=1` y fragmentación final de 50,00 %. |
| 8:10–9:00 | Cierra con la comparación. Deja visible el resumen y detén la grabación. | — | «En contigua, al inicio del archivo le sumo el número lógico y leo una vez. En enlazada, los punteros dejan repartir el archivo entre huecos y para llegar al bloque lógico L leo L más uno. En indexada, el índice ocupa espacio adicional y me dice qué bloque físico contiene los datos. Los tres mecanismos usan el mismo calendario, y el reloj monotónico fija los plazos desde el inicio. Los promedios cuentan las lecturas de bloques por consulta». | La salida final queda en la terminal. Termina cerca del minuto nueve. |

### Si necesitas repetir un tramo

Vuelve a ejecutar el mismo objetivo `make` en la carpeta del proyecto. Cada objetivo fija sus parámetros y su semilla. Si las ubicaciones cambian, comprueba la semilla y el rango al inicio de la salida. Si difieren, vuelve a la carpeta del ZIP de entrega y usa el objetivo de la tabla. Para el caso interactivo de esta guía, la semilla automática puede variar y el tamaño sigue fijo porque los dos límites son 1.024 KB.

Si pierdes una línea, desplázate hacia arriba en la terminal y localiza el evento por su marca `[t=…]`. Revisa que la grabación incluya los tres mecanismos, ambas razones de término, el audio y la última pantalla. El límite del video es 12 minutos.

**Tiempos de referencia medidos** Contigua 72,005 s · enlazada 58,006 s · indexada 58,006 s · fragmentación 44,006 s · interactiva 4,004 s.
