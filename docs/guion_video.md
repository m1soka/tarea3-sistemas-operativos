# Guía de video paso a paso

> Tarea 3 de Sistemas Operativos · Universidad Diego Portales

## Antes de grabar

1. Descarga el archivo `Tarea3_SO20262.zip`. En Ubuntu, abre en el gestor de archivos la carpeta donde quedó el ZIP. Haz clic derecho en un espacio libre y elige **Abrir en una terminal**.
2. Si te faltan GCC, Make o Unzip, instala los tres en Ubuntu con `sudo apt update` y luego `sudo apt install build-essential unzip`. Hazlo antes de grabar.
3. En la terminal abierta junto al ZIP, pega `unzip Tarea3_SO20262.zip` y después `cd tarea3-sistemas-operativos`. Extrae el ZIP una vez. Para otro ensayo, abre la terminal en la carpeta ya extraída.
4. Abre esta guía en otra pantalla, otro dispositivo o al costado. En la grabación comparte la terminal y deja visible la última parte de la salida. Deja habilitado el micrófono y haz una prueba breve con voz. Inicia la grabación definitiva al llegar a la primera fila.

**Duración prevista** 9:00. La suma medida en Linux para los cuatro objetivos y el caso interactivo fue 222,035 s. El resto del tiempo permite compilar, ingresar los parámetros y explicar la salida. Los minutos de la tabla corresponden al video. Las marcas `[t=…]` son segundos desde que arrancó cada simulación. Cuando una fila dice «Sigue la salida», deja el programa ejecutándose y lee la parte correspondiente.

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
| 1:32–2:05 | Sigue la salida desde la primera creación hasta el segundo 34. | — | «Cada dos segundos se intenta crear un archivo. El primero ocupa los bloques cero y uno. Su tamaño es 35.840 bytes y en cada bloque caben 32.768. Divido y redondeo hacia arriba. Uso el primer tramo libre que tenga espacio suficiente. Los puntos en el mapa son bloques libres y las letras D son datos. La tabla muestra el identificador, el inicio y cuántos bloques usa cada archivo». | `[t=2s] CREACION` y `Ubicacion: datos [0..1]`. Después, creaciones a los 4, 6 y 8 s. |
| 2:05–2:14 | Al aparecer `[t=35s]`, señala el bloque 2. | — | «Acaban de borrar el archivo dos. El bloque físico dos vuelve a quedar libre. Un segundo después lo reutiliza el archivo dieciocho». | En la eliminación, `inicio=2` y el mapa muestra `2.` como libre. En la creación de t=36, aparece `2D` de nuevo. |
| 2:14–2:32 | Sigue la salida. Si las líneas avanzan, retómalas al terminar. | — | «Después de los primeros treinta segundos, borro y consulto cada cinco. En la consulta del segundo 35, el bloque lógico cero del archivo quince corresponde al físico 17, su inicio. Leo ese bloque una vez». | En t=35, `logico=0 fisico=17 desplazamiento=2312 B accesos=1`. En t=40 aparecen eliminación, creación y acceso en ese orden. |
| 2:32–3:15 | Señala el mensaje de fin y recorre el resumen de arriba abajo. | — | «En el segundo cuarenta coinciden los tres eventos. Primero se elimina, luego se crea y al final se consulta. La simulación termina con el intento de creación del segundo 62. El nuevo archivo necesita dos bloques y solo queda uno. Hay 31 bloques ocupados de 32, así que el uso es 96,88 por ciento. Se crearon 30 archivos, se eliminaron seis y quedan 24. Hubo seis consultas y seis lecturas de bloques, así que el promedio es uno. En el resumen también se ve la fragmentación externa final y el mayor valor observado durante toda la ejecución». | `FIN` con `requeridos=2 libres=1`. Resumen con fragmentación final de 0,00 %, pico de 33,33 % y promedio de 1,00. |

<!-- page -->

## Asignación enlazada

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 3:15–3:17 | Inicia la segunda demostración. | `make demo-enlazada` | «Ahora cada bloque indica dónde sigue el archivo». | Disco de 1 MB, 16 KB por bloque, 64 bloques, rango de 16 a 64 KB y semilla 7. |
| 3:17–3:50 | Sigue la salida. Ubica la cadena del archivo 6 en t=12. | — | «El bloque mide 16.384 bytes y reservo cuatro para el puntero. Quedan 16.380 bytes de datos. Cada bloque tiene el número físico del siguiente y el último marca el fin. Por eso un archivo de 16 kilobytes necesita dos bloques. El archivo seis ocupa cuatro y los recorre en el orden 14, 15, 16 y 17». | Flechas y `fin` en cada ubicación. En t=12, cadena `14 -> 15 -> 16 -> 17 -> fin`. |
| 3:50–4:11 | Mira los eventos de t=35 a t=38. | — | «La consulta del archivo seis cae en su cuarto bloque. Se llega siguiendo los tres enlaces, con cuatro lecturas en total. Al borrar el archivo once se liberan cuatro bloques. Las siguientes creaciones reutilizan esos bloques, y una cadena salta del 33 al 51». | En t=35, `logico=3 fisico=17 accesos=4` y el archivo 11 libera cuatro bloques desde 30. En t=36, `30 -> 31 -> fin`. En t=38, `32 -> 33 -> 51 -> fin`. |
| 4:11–5:00 | Señala el fin y explica el cálculo del acceso y el promedio. | — | «Para encontrar el bloque divido el byte 49.912 por la capacidad útil, 16.380. El cociente entero es tres y el resto es 772, que indica dónde está el byte dentro del bloque 17. Los huecos se pueden aprovechar aunque estén separados. El intento final pide cuatro bloques y quedan tres, así que termina por falta de espacio. Al cierre quedan 61 bloques ocupados, se reservaron 244 bytes en punteros y las 11 lecturas para cinco consultas dan 2,20 en promedio». | `posicion=49912 B` y `desplazamiento=772 B` en la línea del primer acceso. Al final `requeridos=4 libres=3`, `Punteros reservados: 244 B` y `Promedio de accesos: 2.20`. |

<!-- page -->

## Asignación indexada

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 5:00–5:02 | Inicia la tercera demostración. | `make demo-indexada` | «Este mecanismo reserva bloques para los índices». | Disco de 1 MB, 16 KB por bloque, 64 bloques, rango de 8 a 48 KB y semilla 1. |
| 5:02–5:35 | Fíjate en el primer archivo y en las letras I y D. | — | «El primer archivo usa el índice cero y los bloques de datos uno, dos y tres. Las entradas del índice son punteros de cuatro bytes. Un bloque índice de 16.384 bytes tiene espacio para 4.096 punteros. Una entrada conecta al índice siguiente si se necesita y las otras 4.095 pueden apuntar a datos. Cada bloque de datos conserva toda su capacidad». | En t=2, `datos=3 indices=1` y `I0 -> [1, 2, 3]`. Las posiciones 0 a 3 se ven como `0I 1D 2D 3D`. |
| 5:35–5:54 | Sigue el borrado, el acceso y las dos creaciones que vienen. | — | «Borrar el archivo dos libera su índice y sus dos bloques de datos. El archivo dieciocho reutiliza el índice cuatro y el bloque cinco. El diecinueve reutiliza el seis como índice y pone sus datos en otro lugar. Para la consulta del archivo quince, leo el índice 42 y después el bloque físico 43». | En t=35, `datos=2 indices=1` y `logico=0 fisico=43 accesos=2`. En t=36, la ubicación es `I4 -> [5]` y en t=38 es `I6 -> [51, 52, 53]`. |
| 5:54–6:42 | Señala el fin, los índices y el promedio del resumen. | — | «En este ejemplo basta un índice por archivo. Por eso cada consulta lee dos bloques y el promedio es dos. Si un archivo llena un índice, el puntero reservado permite seguir al próximo y cada índice adicional suma una lectura. En el resumen hay 42 bloques de datos y 22 bloques índice. Ambos se cuentan en la ocupación total. La creación final requería cuatro bloques y el disco ya tenía los 64 ocupados». | `FIN` con `requeridos=4 libres=0`. Resumen con 100,00 % de utilización, 22 índices, cuatro consultas y ocho lecturas. |

<!-- page -->

## Fragmentación externa y cierre

| Minuto aproximado | Qué debo hacer | Comando exacto | Qué debo decir | Qué se debe ver |
|---|---|---|---|---|
| 6:42–7:17 | Ejecuta el caso de fragmentación. Durante las primeras creaciones, señala el mapa. | `make demo-fragmentacion` | «Vuelvo a contigua para mostrar otro motivo de término. Los puntos del mapa representan espacio libre. Cuando el espacio se divide en huecos, el tamaño del mayor hueco indica cuántos bloques consecutivos hay disponibles. El programa calcula el porcentaje de bloques libres que quedan fuera del tramo mayor». | Disco de 1 MB, 32 KB por bloque, rango de 8 a 55 KB y semilla 7. En las primeras creaciones los bloques libres están en un solo tramo. |
| 7:17–7:28 | Mira el t=35 y deja visible la terminal hasta el final. | — | «Aquí el bloque lógico uno se lee en el físico ocho porque el archivo empieza en siete. Más adelante, la eliminación del segundo 45 deja dos huecos de un bloque cada uno». | En t=35, `logico=1 fisico=8 accesos=1`. En t=45 quedan libres los bloques 23 y 31, y `mayor_tramo=1`. |
| 7:28–8:10 | Señala la línea de fin y la fragmentación final. | — | «En el segundo 46 llega un archivo que necesita dos bloques. Hay dos libres separados en dos tramos de un bloque. Esa es la condición de fragmentación externa. Un bloque libre de los dos está fuera del mayor tramo, así que el porcentaje es 50. En la primera demo contigua quedaba un solo bloque libre y la solicitud era de dos. Esa vez la causa fue espacio insuficiente». | `FIN motivo=fragmentacion externa` con `requeridos=2 libres=2 mayor_tramo=1` y fragmentación final de 50,00 %. |
| 8:10–9:00 | Cierra con la comparación. Deja visible el resumen y detén la grabación. | — | «En contigua, al inicio del archivo le sumo el número lógico y leo una vez. En enlazada, los punteros dejan repartir el archivo entre huecos y para llegar al bloque lógico L leo L más uno. En indexada, el índice ocupa espacio adicional y me dice qué bloque físico contiene los datos. Las tres simulaciones usan el mismo calendario, y el reloj monotónico fija los plazos desde el inicio. Los promedios cuentan las lecturas de bloques por consulta». | La salida final queda en la terminal. Termina cerca del minuto nueve. |

### Si necesitas repetir un tramo

Vuelve a ejecutar el mismo objetivo `make` en la carpeta del proyecto. Cada objetivo fija sus parámetros y su semilla. Si las ubicaciones cambian, comprueba la semilla y el rango al inicio de la salida. Si difieren, vuelve a la carpeta del ZIP de entrega y usa el objetivo de la tabla. Para el caso interactivo de esta guía, la semilla automática puede variar y el tamaño sigue fijo porque los dos límites son 1.024 KB.

Si pierdes una línea, desplázate hacia arriba en la terminal y localiza el evento por su marca `[t=…]`. Revisa que la grabación incluya los tres mecanismos, ambas razones de término, el audio y la última pantalla. El límite del video es 12 minutos.

**Tiempos de referencia medidos** Contigua 62,007 s · enlazada 56,004 s · indexada 54,006 s · fragmentación 46,016 s · interactiva 4,002 s.
