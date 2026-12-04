# GCON45 TEST 1.1

[English](README.md) | **Español**

Disco de PlayStation para diagnosticar la pistola Namco G-Con45 (GunCon NPC-103)
en consola real, core FPGA o emulador. Bare-metal, sin SDK.

- Interfaz en inglés (por defecto) y en español.
- Pantallas de datos crudos, puntería, disparo y calibración.
- Minijuego de tiro a la diana.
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

Versión 1.1 en Mednafen (NTSC 240): DATOS, PUNTERIA, DISPARO, CALIBRACION, JUEGO
y OPCIONES.

![Las seis pantallas de GCON45 TEST 1.1](media/screens_es.png)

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
| A (izquierda)      | Siguiente pantalla (actúa al soltar)             |
| B (derecha)        | Acción de la pantalla (ver más abajo)            |
| A mantenido + B    | Cambiar PAL (320x256) / NTSC (320x240)           |
| Gatillo            | Disparo, con sonido (y destello blanco si toca)  |

Mando normal opcional (cualquier puerto): L1/R1 pantalla anterior/siguiente,
X acción, SELECT PAL/NTSC, TRIÁNGULO borra contadores.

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
| JUEGO       | Minijuego de tiro a la diana                  | Recargar              |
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

## Minijuego

Conviene calibrar antes. Ve a JUEGO y dispara para empezar.

- 20 dianas, cargador de 6 balas.
- Para recargar, dispara fuera de la pantalla (ese tiro no cuenta) o pulsa B.
- Con el cargador vacío el gatillo hace clic en lugar de disparar.
- Puntos por impacto: 100 en el centro, 60 en el anillo medio, 30 en el exterior,
  más una prima por rapidez de hasta 50.
- Las dianas duran 2,5 s al principio y 1,2 s al final. Se mueven a partir de la
  novena y más deprisa a partir de la decimoquinta.
- El récord se conserva hasta apagar o reiniciar la consola.
- El juego necesita la pistola: con el mando no se puede disparar.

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
  minijuego no coloca dianas en la parte inferior.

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

**Versión 1.1**: probada solo en Mednafen 1.29 (módulo PSX, pistola emulada con
el ratón), cargando el programa desde una ROM de arranque mínima propia en lugar
de la BIOS de Sony. Todas las pantallas en los dos idiomas, partidas completas en
NTSC y PAL y sonido comprobado sobre la grabación de audio del emulador. **Aún no
probada en hardware real ni en un core FPGA.**

**Versión 1.0**: probada además en un core PlayStation en Analogue Pocket con
Analogizer, con una G-Con45 real sobre CRT en PAL 256: la pistola responde y da
lecturas válidas.

**Sin confirmar**: consola real y arranque desde CD con una BIOS de Sony.

Protocolo: https://psx-spx.consoledev.net/controllersandmemorycards/
