# GCON45 TEST 1.0

Disco de PlayStation para diagnosticar la pistola Namco G-Con45 (GunCon NPC-103)
en consola real, core FPGA o emulador. Bare-metal, sin SDK.

## En funcionamiento

Analogue Pocket con Analogizer, CRT Sony Trinitron y G-Con45 (NPC-103), en
PAL 256.

Pantalla PUNTERIA, con el rastro de la pistola:

![Pantalla PUNTERIA en un CRT con el rastro de la pistola](media/1796331807012.jpg)

Pantalla DATOS, con la pistola identificada (ID 5A63):

![Pantalla DATOS en un CRT con la G-Con45 identificada](media/1796331806978.jpg)

## Capturas

Pantallas DATOS, PUNTERIA, DISPARO y CALIBRACION en Mednafen (NTSC 240):

![Las cuatro pantallas de GCON45 TEST en Mednafen](media/GCON45%20TEST%20pantallas.png)

## Videos
[https://youtube.com/shorts/QxbJsosdZYU?feature=share](https://youtube.com/shorts/QxbJsosdZYU?feature=share)

## Contenido

    build/gcon45test.bin + .cue   imagen de disco (MODE2/2352)
    build/GCONTEST.EXE            el mismo programa como PS-EXE suelto
    src/                          codigo fuente
    tools/mkcd.py                 generador de BIN/CUE
    build.py                      compilacion

## Requisitos para que la pistola lea

- Pantalla CRT.
- La pistola necesita la sincronia de video en su conector RCA (video compuesto,
  o el csync que le lleves), de la misma senal que se esta mostrando.
- Zona apuntada con suficiente brillo.

## Controles (solo con la pistola)

| Boton          | Funcion                                   |
|----------------|-------------------------------------------|
| A (izquierda)  | Siguiente pantalla (actua al soltar)      |
| B (derecha)    | Accion de la pantalla                     |
| A mantenido + B| Cambiar PAL (320x256) / NTSC (320x240)    |
| Gatillo        | Disparo con destello blanco               |

Mando normal opcional (cualquier puerto): L1/R1 pantalla, X accion,
SELECT PAL/NTSC, TRIANGULO borra contadores.

## Pantallas

1. **DATOS**: ID de cada puerto, bytes crudos de la respuesta, numero de /ACK y
   su latencia maxima, botones, X/Y crudos, estado, dispersion de las ultimas 64
   lecturas y contadores de errores. B cambia el fondo (prueba de umbral de brillo).
2. **PUNTERIA**: cruz y rastro en tiempo real sobre rejilla de referencia.
3. **DISPARO**: fondo negro, cinco dianas, destello al disparar, impactos y error.
   `LUZ EN FRAME +n` es el numero de frames desde el gatillo hasta la primera
   lectura con luz.
4. **CALIBRACION**: dos disparos (esquinas opuestas) y comprobacion en el centro.
   Se guarda solo en RAM, por separado para PAL y NTSC. B recupera los valores
   por defecto.

## Como interpretar lo que sale

| Lectura                 | Significado                                          |
|-------------------------|------------------------------------------------------|
| ID 5A63                 | La pistola responde por el bus                       |
| X=0001 Y=000A (SIN LUZ) | No ve el haz: apunta fuera, fondo oscuro o sin sync  |
| X=0001 Y=0005           | Luz inesperada durante el VSYNC (lampara, sol)       |
| SIN LUZ permanente      | Con fondo claro: revisar la senal de video/csync     |
| LUZ EN FRAME +2         | Lo normal apuntando a negro                          |
| LUZ EN FRAME +1         | Ya veia luz antes del destello (no apuntabas a negro)|
| LUZ EN FRAME +3 o mas   | Hay retardo de frames en la cadena de video          |
| ERR BUS subiendo        | Se pierde la comunicacion con la pistola             |

## Arranque y licencia

La imagen NO incluye los datos de licencia de Sony (area de sistema vacia).

- Las BIOS japonesas y algunas europeas se niegan a arrancarla.
- Mednafen no la reconoce como disco de PSX: usar `-force_module psx`.
- Si hace falta, se puede copiar el area de sistema de un volcado propio
  (de la misma region que la consola):

      python build.py --license-from mi_juego.bin

## Compilar

Hace falta Python 3 y un GCC para MIPS little-endian (`mipsel-none-elf-gcc` o
`mipsel-linux-gnu-gcc`).

    python build.py [--prefix mipsel-none-elf-]

## Estado de las pruebas

Probado en Mednafen 1.29 (modulo PSX, pistola emulada con el raton), cargando el
programa desde una ROM de arranque minima propia en lugar de la BIOS de Sony.
Imagen verificada con `isoinfo` y comprobacion EDC/ECC.

Probado tambien en un core PlayStation en Analogue Pocket con Analogizer, con
una G-Con45 real sobre CRT en PAL 256: la pistola responde y da lecturas validas.

**Sin confirmar**: consola real y el arranque desde CD con una BIOS de Sony.

Protocolo: https://psx-spx.consoledev.net/controllersandmemorycards/
