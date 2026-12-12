# Diagrama de conexión — ESP32 DevKit v1 ↔ TFT IPS 1.14" ST7789V

Esta guía corresponde exactamente a la configuración definida en [`main/display_config.h`](../main/display_config.h) para la pantalla:

- **Panel (flex FPC 13 pines):** `NFP114H-01AF`
- **Controlador:** `ST7789V` (IPS RGB, `135 × 240` px)
- **Interfaz:** SPI de 4 hilos (`4-SPI`) en cabezal de 8 pines (`J1`)
- **PCB:** `Ver:1.1` (**3.3 V** en alimentación y lógica)

> [!WARNING]
> **Antes de conectar cualquier cable:**
> 1. **Desconecta el USB** del ESP32.
> 2. Conecta `VCC` únicamente a **`3V3`** (nunca a `VIN`/`5V`).
> 3. Guíate siempre por la **serigrafía impresa** en el cabezal `J1` de tu pantalla (el orden físico de los 8 pines puede variar según el fabricante).

---

## Diagrama visual

![Diagrama de conexión ESP32 - ST7789V](wiring-diagram.svg)

---

## Diagrama lógico (Mermaid)

```mermaid
flowchart LR
    subgraph ESP32["ESP32 DevKit v1 (VSPI / SPI3_HOST)"]
        E_GND["GND"]
        E_3V3["3V3 (3.3 V)"]
        E_18["GPIO 18 (D18 / SCLK)"]
        E_23["GPIO 23 (D23 / MOSI)"]
        E_22["GPIO 22 (D22)"]
        E_21["GPIO 21 (D21)"]
        E_5["GPIO 5 (D5 / CS)"]
        E_4["GPIO 4 (D4)"]
    end

    subgraph TFT["TFT 1.14 ST7789V (Cabezal J1)"]
        T_GND["GND"]
        T_VCC["VCC (3.3 V)"]
        T_SCL["SCL / SCK"]
        T_SDA["SDA / MOSI"]
        T_RES["RES / RST"]
        T_DC["DC / RS"]
        T_CS["CS"]
        T_BLK["BLK / BL"]
    end

    E_GND ---|"Masa común"| T_GND
    E_3V3 ---|"3.3 V"| T_VCC
    E_18 ---|"SPI Clock (20 MHz)"| T_SCL
    E_23 ---|"SPI Data"| T_SDA
    E_22 ---|"Reset"| T_RES
    E_21 ---|"Data / Command"| T_DC
    E_5 ---|"Chip Select"| T_CS
    E_4 ---|"Backlight"| T_BLK
```

---

## Tabla de cableado (pin a pin)

| Pin en pantalla (`J1`) | Nombres alternativos en serigrafía | Pin en ESP32 DevKit v1 | Color sugerido | Función |
| :--- | :--- | :--- | :--- | :--- |
| **`GND`** | `G` | **`GND`** | Negro | Tierra común |
| **`VCC`** | `3V3`, `VDD` | **`3V3`** | Rojo | Alimentación **3.3 V** |
| **`SCL`** | `SCK`, `CLK`, `SCLK` | **`GPIO 18`** (`D18`) | Amarillo | Reloj SPI (VSPI SCLK) |
| **`SDA`** | `MOSI`, `DIN`, `SDI` | **`GPIO 23`** (`D23`) | Verde | Datos SPI (VSPI MOSI) |
| **`RES`** | `RST`, `RESET` | **`GPIO 22`** (`D22`) | Naranja | Reset por hardware |
| **`DC`** | `RS`, `A0`, `D/C` | **`GPIO 21`** (`D21`) | Azul | Comando (`0`) / Dato (`1`) |
| **`CS`** | `CE`, `SS` | **`GPIO 5`** (`D5`) | Morado | Chip Select (VSPI CS) |
| **`BLK`** | `BL`, `LEDA`, `LED` | **`GPIO 4`** (`D4`) | Blanco | Luz de fondo (`1` = encendida) |

---

## Ubicación física en ESP32 DevKit v1 (30 pines, vista superior)

En la mayoría de placas **ESP32 DevKit v1 de 30 pines** (con el puerto USB hacia abajo), **los 8 pines quedan del mismo lado (lado derecho)**, lo que hace el cableado muy limpio:

```text
               ┌────────────────────────┐
               │      [ Antena ]        │
               │                        │
        EN  ── │ 1                   30 │ ── D23  ───► SDA / MOSI
        VP  ── │ 2                   29 │ ── D22  ───► RES / RST
        VN  ── │ 3                   28 │ ── TX0
       D34  ── │ 4                   27 │ ── RX0
       D35  ── │ 5                   26 │ ── D21  ───► DC
       D32  ── │ 6                   25 │ ── D19
       D33  ── │ 7                   24 │ ── D18  ───► SCL / SCK
       D25  ── │ 8                   23 │ ── D5   ───► CS
       D26  ── │ 9                   22 │ ── TX2
       D27  ── │ 10                  21 │ ── RX2
       D14  ── │ 11                  20 │ ── D4   ───► BLK / BL
       D12  ── │ 12                  19 │ ── D2
       D13  ── │ 13                  18 │ ── D15
       GND  ── │ 14                  17 │ ── GND  ───► GND
       VIN  ── │ 15                  16 │ ── 3V3  ───► VCC (3.3 V)
               │         [USB]          │
               └────────────────────────┘
```

*(Si tu placa ESP32 es de **38 pines**, `3V3` suele estar arriba a la izquierda; verifica siempre el texto impreso junto a cada pin.)*

---

## Verificación rápida al encender

1. Revisa doble vez **`VCC → 3V3`** y **`GND → GND`** antes de conectar el cable USB.
2. Compila y carga el proyecto desde WSL Debian:
   ```bash
   ln -s "/mnt/c/Users/BBVA/Documents/proyectos esp32/esp32-st7789v-114" ~/esp32-st7789v-114 2>/dev/null || true
   cd ~/esp32-st7789v-114
   . ~/esp/esp-idf/export.sh
   idf.py set-target esp32
   idf.py build
   idf.py -p /dev/ttyUSB0 flash monitor
   ```
3. **Qué debes ver en la pantalla:**
   - 8 barras horizontales de colores (rojo, verde, azul, amarillo, cian, magenta, blanco, negro) durante 3 segundos, seguidas por pantallas completas en rojo, verde, azul y blanco (1 segundo cada una) en bucle.

### Diagnóstico rápido si algo no sale a la primera

| Síntoma | Causa más probable | Qué revisar |
| :--- | :--- | :--- |
| Pantalla completamente apagada (sin luz) | Sin alimentación o `BLK` desconectado | Revisa `3V3`, `GND` y `BLK → GPIO 4` (o prueba conectar `BLK` directo a `3V3` para descartar). |
| Luz de fondo encendida (gris oscuro), sin imagen | `SCL`/`SDA`/`DC`/`RES`/`CS` intercambiados o flojos | Verifica los 5 cables SPI y baja `LCD_SPI_CLOCK_HZ` a `10 * 1000 * 1000` si usas cables largos. |
| Colores invertidos (blanco se ve negro, rojo se ve cian) | Tu lote de panel no requiere inversión | Cambia `esp_lcd_panel_invert_color(panel_handle, true)` a `false` en [`main/main.c`](../main/main.c). |
| Franja con ruido en un borde de la pantalla | Pequeño ajuste de offset GRAM | Ajusta `LCD_OFFSET_X` (52 o 53) y `LCD_OFFSET_Y` (40) en [`main/display_config.h`](../main/display_config.h). |
