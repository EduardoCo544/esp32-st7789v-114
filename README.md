# ESP32 + TFT LCD IPS 1.14" (ST7789V)

Repositorio experimental en **ESP-IDF (C)** para probar un módulo de pantalla TFT LCD IPS a color de 1.14 pulgadas con un **ESP32 clásico (WROOM / DevKit v1)**, desarrollado desde **WSL (Debian)**.

## Especificaciones de la pantalla

Según la serigrafía de la placa y el cable flexible (FPC):

- **Modelo del panel (flex):** `NFP114H-01AF` (FPC de 13 pines soldado a la placa)
- **Controlador (Driver IC):** `ST7789V`
- **Tamaño y tipo:** 1.14 pulgadas, panel IPS RGB a color
- **Resolución:** `135 × 240` píxeles
- **Interfaz:** SPI de 4 hilos (`4-SPI`) mediante cabezal de 8 pines (`J1`)
- **Versión de placa (PCB):** `Ver:1.1` (operación a **3.3 V** en alimentación y lógica)

> **Importante:** Alimenta `VCC` con **3.3 V** (no conectes a 5 V salvo confirmar explícitamente un regulador integrado en la PCB). Las señales lógicas del ESP32 ya operan a 3.3 V.

## Conexiones sugeridas (J1 ↔ ESP32 DevKit v1)

Consulta el diagrama gráfico y el mapa físico completo en [`docs/wiring.md`](docs/wiring.md) (y el diagrama SVG en [`docs/wiring-diagram.svg`](docs/wiring-diagram.svg)). Los pines pueden ajustarse en [`main/display_config.h`](main/display_config.h).

| Pin en módulo (`J1`) | Función | GPIO ESP32 | Notas |
| :--- | :--- | :--- | :--- |
| `GND` | Tierra | `GND` | Masa común |
| `VCC` | Alimentación | `3V3` | 3.3 V |
| `SCL` / `SCK` | SPI Clock | `GPIO 18` | VSPI SCLK |
| `SDA` / `MOSI` | SPI Data | `GPIO 23` | VSPI MOSI |
| `RES` / `RST` | Reset | `GPIO 22` | Reset por hardware |
| `DC` | Data / Command | `GPIO 21` | Selección comando/dato |
| `CS` | Chip Select | `GPIO 5` | VSPI CS |
| `BLK` / `BL` | Backlight | `GPIO 4` | Alto = encendido (apto para PWM) |

## Notas técnicas del ST7789V (135 × 240)

- **Offsets de GRAM:** El ST7789V maneja una memoria interna de `240 × 320`. Para un panel físico de `135 × 240`, el proyecto configura `esp_lcd_panel_set_gap(panel, 52, 40)` en orientación vertical (para horizontal `240 × 135`, normalmente `x = 40, y = 53`).
- **Inversión de color IPS:** Se activa `esp_lcd_panel_invert_color(panel, true)`. Si observas colores invertidos en tu lote de panel, cámbialo a `false` en `main/main.c`.
- **Orden de bytes RGB565:** El ST7789V recibe RGB565 en big-endian por SPI; `main.c` incluye `rgb565_be()` para realizar el intercambio de bytes.

## Flujo de trabajo en WSL (Debian)

### 1. Ubicación del repositorio y espacios en la ruta

Este repositorio se encuentra en Windows y es accesible desde WSL Debian en:

```bash
cd "/mnt/c/Users/BBVA/Documents/proyectos esp32/esp32-st7789v-114"
```

> **Consejo para ESP-IDF en WSL:** Algunas versiones de CMake/ESP-IDF no toleran bien los espacios en la ruta padre (`proyectos esp32`), y además compilar sobre `/mnt/c` puede ser más lento. Si `idf.py build` muestra un error por espacios en la ruta, puedes crear un enlace simbólico sin espacios dentro de tu `$HOME` en Debian:
>
> ```bash
> ln -s "/mnt/c/Users/BBVA/Documents/proyectos esp32/esp32-st7789v-114" ~/esp32-st7789v-114
> cd ~/esp32-st7789v-114
> ```

### 2. Configuración de Git para Windows + WSL

Este repositorio incluye `.gitattributes` (forzando `LF`) y configuración local recomendada para NTFS montado en WSL:

- `core.filemode = false` (evita falsos cambios de permisos `0777` en `/mnt/c`)
- `core.autocrlf = input` (mantiene saltos de línea `LF`)

### 3. Compilar y flashear con ESP-IDF

Con tu entorno ESP-IDF activado en Debian (por ejemplo `. ~/esp/esp-idf/export.sh`):

```bash
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

### 4. Conectar el ESP32 por USB a WSL

Desde PowerShell en Windows (como administrador) usando `usbipd-win`:

```powershell
usbipd list
usbipd bind --busid <BUSID>
usbipd attach --wsl --busid <BUSID>
```

Luego verifica el puerto en Debian con `ls /dev/ttyUSB* /dev/ttyACM*` (asegúrate de que tu usuario pertenezca al grupo `dialout`: `sudo usermod -aG dialout $USER`).
