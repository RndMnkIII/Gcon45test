# GCON45 TEST 1.2

[English](README.md) | **Español**

Disco de PlayStation para diagnosticar la pistola Namco G-Con45 (GunCon NPC-103)
en consola real, core FPGA o emulador. Bare-metal, sin SDK.

- Interfaz en inglés (por defecto) y en español.
- Pantallas de datos crudos, puntería, disparo y calibración.
- Juego de tiro a la diana: 30 niveles, dianas en movimiento, objetos que no hay
  que tocar, pausa, tabla de los 10 mejores y partida guardada en Memory Card.
- Efectos de sonido sintetizados al compilar (sin muestras de terceros).

En pantalla los textos van en mayúsculas y sin acentos, por limitación de la
fuente.

## En funcionamiento

Analogue Pocket con Analogizer, CRT Sony Trinitron y G-Con45 (NPC-103), en
PAL 256. Las fotos son de la versión 1.0.

Pantalla PUNTERIA, con el rastro de la pistola:

![Pantalla PUNTERIA en un CRT con el rastro de la pistola](media/1796331807012.jpg)

Pantalla DATOS, con la pistola identificada (ID 5A63):

![Pantalla DATOS en un CRT con la G-Con45 identificada](media/1796331806978.jpg)

## Capturas

Versión 1.2 en Mednafen (NTSC 240): DATOS, PUNTERIA, DISPARO, CALIBRACION, JUEGO
y OPCIONES.

![Las seis pantallas de GCON45 TEST 1.2](media/screens_es.png)

El juego: menú, presentación del nivel, nivel 28, pausa, entrada de iniciales y
tabla de récords.

![El juego de GCON45 TEST 1.2](media/game_es.png)

## Videos
[https://youtube.com/shorts/QxbJsosdZYU?feature=share](https://youtube.com/shorts/QxbJsosdZYU?feature=share)

## Contenido

    build/gcon45test.bin + .cue   imagen de disco (MODE2/2352)
    build/GCONTEST.EXE            el mismo programa como PS-EXE suelto
    src/                          código fuente
    tools/mkcd.py                 generador de BIN/CUE
    tools/mksfx.py                sintetizador de sonidos y codificador SPU-ADPCM
    build.py                      compilación

## Requisitos para que la pistola lea

- Pantalla CRT.
- La pistola necesita la sincronía de vídeo en su conector RCA (vídeo compuesto,
  o el csync que le lleves), de la misma señal que se está mostrando.
- Zona apuntada con suficiente brillo.

## Controles (solo con la pistola)

| Botón              | Función                                          |
|--------------------|--------------------------------------------------|
| A (izquierda)      | Siguiente pantalla (al soltar). Jugando: pausa   |
| B (derecha)        | Acción de la pantalla (ver más abajo)            |
| A mantenido + B    | Cambiar PAL (320x256) / NTSC (320x240)           |
| Gatillo            | Disparo, con sonido (y destello blanco si toca)  |

Mando normal opcional (cualquier puerto): L1/R1 pantalla anterior/siguiente,
X acción, SELECT PAL/NTSC, TRIÁNGULO borra contadores. En el juego, START pausa,
la cruceta mueve un cursor por las opciones o las letras y X elige.

Con una partida en marcha no se puede cambiar de pantalla ni de modo de vídeo.

## Idioma

El programa arranca en inglés. Para pasar a español, pulsa A hasta la pantalla
OPTIONS y pulsa B. Con B de nuevo vuelve al inglés. La elección solo se guarda
en RAM.

## Pantallas

| Pantalla    | Para qué sirve                                | Botón B               |
|-------------|-----------------------------------------------|-----------------------|
| DATOS       | Información cruda de la pistola y del bus     | Cambiar fondo         |
| PUNTERIA    | Cruz y rastro en vivo sobre una referencia    | Cambiar fondo         |
| DISPARO     | Cinco dianas sobre negro, impactos y error    | Borrar marcas         |
| CALIBRACION | Calibración por dos puntos                    | Valores por defecto   |
| JUEGO       | Juego de tiro a la diana                      | Recargar              |
| OPCIONES    | Idioma, modo de vídeo y estado del sonido     | Cambiar idioma        |

- **DATOS**: ID de cada puerto, bytes crudos de la respuesta, número de /ACK y
  su latencia máxima, botones, X/Y crudos, estado, dispersión de las últimas 64
  lecturas y contadores de errores. Los fondos sirven para probar el umbral de
  brillo.
- **PUNTERIA**: el gatillo borra el rastro.
- **DISPARO**: `LUZ EN FRAME +n` es el número de frames desde el gatillo hasta
  la primera lectura con luz. `DISPAROS` y `FALLOS` cuentan solo los tiros hechos
  en esta pantalla.
- **CALIBRACION**: dos disparos en esquinas opuestas y comprobación en el centro.
  Se guarda solo en RAM, por separado para PAL y NTSC.
- **OPCIONES**: el gatillo reproduce el disparo, para probar el audio.

## El juego

Conviene calibrar antes de entrar en JUEGO. Todo se hace con la pistola: dispara
a las opciones del menú.

- 30 niveles. Cada uno pide un número de aciertos en un tiempo límite.
- 3 vidas. Quedarse sin tiempo cuesta una y el nivel vuelve a empezar. Vida
  extra al superar los niveles 10 y 20 (5 como máximo).
- Cargador de 6 balas. Para recargar, dispara fuera de la pantalla (ese tiro no
  cuenta) o pulsa B.
- **A** pausa. Desde la pausa se puede seguir, guardar y salir, o salir.
  También se pausa solo si se desconecta la pistola.

### Dificultad

| Niveles | Movimiento nuevo | Niveles | Movimiento nuevo |
|---------|------------------|---------|------------------|
| 1-3     | Dianas quietas   | 16-18   | En círculo       |
| 4-6     | Deslizantes      | 19-21   | En ocho          |
| 7-9     | Ping-pong        | 22-24   | Saltarinas       |
| 10-12   | Zigzag           | 25-27   | En espiral       |
| 13-15   | Ondulantes       | 28-30   | Todo a la vez    |

Además las dianas se hacen más pequeñas y rápidas. Hay 2 a la vez desde el nivel
3, 3 desde el 10 y 4 desde el 20. Desde el nivel 10 desaparecen pasado un rato.

**No dispares** a las caras sonrientes (desde el nivel 5, -500) ni a las bombas
(desde el 11, -1000). Hasta tres a la vez.

### Puntuación

Puntos, primas y castigos se multiplican según el nivel: x1 en los niveles 1-6 y
uno más cada 6 niveles, hasta x5.

| Suceso                          | Puntos              |
|---------------------------------|---------------------|
| Centro / anillo medio / exterior | 500 / 300 / 200    |
| 5 / 10 aciertos seguidos        | acierto x1,5 / x2   |
| Segundo sobrante al superar     | 100                 |
| Nivel sin fallos                | 2000                |
| Cara / bomba                    | -500 / -1000        |

La puntuación no baja de 0 y se detiene en 999990.

### Los 10 mejores

Si la puntuación final entra en la tabla, dispara hasta tres iniciales y después
OK (A o B borra). La tabla empieza así:

    RND 100000   MNK 90000   III 80000   POC 70000   KET 60000
    ANA  50000   LOG 40000   IZE 30000   R..  20000   PSX 10000

## Memory Card

El juego guarda la tabla de récords y una partida en curso.

- Necesita **un bloque libre** en una tarjeta con formato. El programa nunca
  formatea y solo escribe su bloque y la entrada de directorio de ese bloque.
- Se guarda a mano: desde el menú, la pausa (GUARDAR Y SALIR), entre niveles o
  desde la tabla. Se carga solo la primera vez que entras en JUEGO, o desde el
  menú.
- Una partida guardada continúa desde el **principio del nivel**, con los puntos
  y vidas que tenías entonces. Una partida terminada ya no se puede continuar
  una vez que vuelves a guardar.
- Se mira primero la ranura 1 y después la 2. El mensaje indica cuál se ha usado.
- El bloque se llama `BASLUS-99945GCON45` (título GCON45 TEST). Ese código de
  producto es inventado.
- Core PlayStation en Analogue Pocket: según su README, la tarjeta virtual de la
  ranura 1 se conserva en la SD, en `Saves/playstation/`, y se escribe unos
  segundos después de que el juego guarde. Sal desde el menú de la Pocket.

## Cómo interpretar lo que sale

| Lectura                         | Significado                                         |
|---------------------------------|-----------------------------------------------------|
| ID 5A63                         | La pistola responde por el bus                      |
| X=0001 Y=000A (SIN LUZ)         | No ve el haz: apunta fuera, fondo oscuro o sin sync |
| X=0001 Y=0005                   | Luz inesperada durante el VSYNC (lámpara, sol)      |
| AUN SIN LUZ: REVISA VIDEO/CSYNC | En DATOS: ni una lectura válida y fondo no negro    |
| LUZ EN FRAME +2                 | Lo normal apuntando a negro                         |
| LUZ EN FRAME +1                 | Ya veía luz antes del destello                      |
| LUZ EN FRAME +3 o más           | Hay retardo de frames en la cadena de vídeo         |
| ERR BUS subiendo                | Se pierde la comunicación con la pistola            |

## Problemas conocidos

- En modo NTSC, en un montaje concreto, el cursor de la pistola no bajaba de la
  línea 212 (en PAL cubría toda la pantalla). La causa no está identificada. El
  juego no coloca dianas ni botones por debajo de la línea 203 en NTSC (224 en
  PAL).

## Arranque y licencia

La imagen NO incluye los datos de licencia de Sony (área de sistema vacía).

- Las BIOS japonesas y algunas europeas se niegan a arrancarla.
- Mednafen no la reconoce como disco de PSX: usar `-force_module psx`.
- Si hace falta, se puede copiar el área de sistema de un volcado propio (de la
  misma región que la consola):

      python build.py --license-from mi_juego.bin

## Compilar

Hace falta Python 3 y un GCC para MIPS little-endian (`mipsel-none-elf-gcc` o
`mipsel-linux-gnu-gcc`).

    python build.py [--prefix mipsel-none-elf-]

## Estado de las pruebas

**Versión 1.2**: probada solo en Mednafen 1.29 (módulo PSX, pistola emulada con
el ratón), cargando el programa desde una ROM de arranque mínima propia en lugar
de la BIOS de Sony. Comprobado: niveles 1-6 jugados seguidos, compilaciones de
prueba que empiezan en los niveles 28 y 30, penalizaciones, fin de partida y
final del juego, entrada de iniciales, pausa y mando, NTSC y PAL, inglés y
español. Memory Card (emulada): guardar, cargar tras reiniciar, tarjeta con otros
juegos (sus datos quedaron idénticos byte a byte), tarjeta llena, sin formato y
sin tarjeta. Los recorridos de los 30 niveles se comprobaron además en el PC:
nada se sale de la zona de juego. **No se han jugado los 30 niveles de un tirón y
aún no está probada en hardware real ni en un core FPGA, tampoco la Memory
Card.**

**Versión 1.0**: probada además en un core PlayStation en Analogue Pocket con
Analogizer, con una G-Con45 real sobre CRT en PAL 256: la pistola responde y da
lecturas válidas.

**Sin confirmar**: consola real y arranque desde CD con una BIOS de Sony.

Protocolo: https://psx-spx.consoledev.net/controllersandmemorycards/
