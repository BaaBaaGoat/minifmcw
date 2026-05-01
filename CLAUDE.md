# FMCW Radar Altimeter — Project Guide

## What This Project Is

STM32H743VGT6-based FMCW (Frequency Modulated Continuous Wave) radar altimeter for UAV/drone applications. Measures altitude via 5 GHz radar, fuses with a VL53L0X laser ToF sensor, and reports distance over MAVLink to a flight controller.

## Hardware

| Component | Detail |
|-----------|--------|
| MCU | STM32H743VGT6 (Cortex-M7, 480 MHz) |
| Radar PLL | LMX2491 via SPI1 (5.25–5.75 GHz chirp) |
| Laser ToF | VL53L0X via I2C1 (30–2000 mm) |
| Attenuator | ARW621 via GPIO (PB0/PB2 data/clock, PE7/PE8 latch) |
| ADC | ADC1 ch4, 16-bit, 1 MHz, triggered by TIM6, DMA |
| Debug UART | USART1 @ 921600 (COM13) |
| FC UART | USART2 MAVLink input/output |
| USB | OTG FS CDC virtual COM port |

**Startup message:** `"Baa~~"` sent on USART1 at boot (`main.c:208`).

## Key Radar Parameters

```
FMCW chirp:  5.25 → 5.75 GHz  (500 MHz BW)
Ramp time:   8192 µs
ADC rate:    1 MHz
FFT size:    16384 points
Frame rate:  30 Hz
Bin width:   ~122 Hz → ~3.7 cm range resolution
```

## Project Structure

```
Core/Src/
  main.c              Main loop, HAL init, radar_laser_fusion()
  radar_parse.c       FFT → distance/velocity/quality
  mavlink_parser.c    MAVLink RX handler, DISTANCE_SENSOR TX
  fft16384.c          16384-point real FFT
  fft_tables.c        FFT twiddle factor tables (large, do not edit)
  stm32h7xx_hal_msp.c Peripheral clock/DMA/GPIO init (CubeMX generated)
  stm32h7xx_it.c      ISRs

Core/Inc/
  main.h              GPIO defines
  mavlink_parser.h    MAVLink state machine types
  radar_parse.h       radar_parse() declaration

Drivers/others/
  LMX2491.c/h         PLL synthesizer driver
  ARW621.c/h          Attenuator control
  radar_collector.c/h ADC double-buffer collection
  VL53L0X.c/h         ToF sensor driver

USB_DEVICE/App/
  usbd_cdc_if.c       USB CDC interface (debug streaming)

upper/
  realtime_fft.py     PC-side FFT visualization via USB CDC

MDK-ARM/
  FMCW.uvprojx       Keil µVision project (target: "FMCW")
```

## Key Functions

| Function | File | Purpose |
|----------|------|---------|
| `radar_laser_fusion()` | `main.c:108` | Fuse radar + laser, pick best source |
| `radar_parse()` | `radar_parse.c` | FFT, peak detection, distance/velocity |
| `OnMavlink()` | `mavlink_parser.c` | Parse incoming MAVLink messages |
| `commit_distsensor()` | `mavlink_parser.c` | Send DISTANCE_SENSOR MAVLink message |
| `VL53L0X_readRangeContinuousMillimeters()` | `VL53L0X.c` | Read laser distance |

## Sensor Fusion Logic (`main.c:108`)

- `laserdist < 1000 mm` → use laser only, quality = 100
- `1000–2000 mm` → blended (linearly interpolated)
- `> 2000 mm` → use radar, quality = signal_quality (0–100%)

## Build & Flash (Keil CLI)

Keil executable: `C:\Keil_v5\UV4\UV4.exe`  
Project file: `MDK-ARM\FMCW.uvprojx`  
Target name: `FMCW`

```bat
# Incremental build
"C:\Keil_v5\UV4\UV4.exe" -b MDK-ARM\FMCW.uvprojx -j0 -o build.log

# Rebuild all
"C:\Keil_v5\UV4\UV4.exe" -r MDK-ARM\FMCW.uvprojx -j0 -o build.log

# Flash
"C:\Keil_v5\UV4\UV4.exe" -f MDK-ARM\FMCW.uvprojx -j0 -o flash.log

# Start debugger (requires init script)
"C:\Keil_v5\UV4\UV4.exe" -d MDK-ARM\FMCW.uvprojx
```

Exit codes: 0 = OK, 1 = warnings, 2 = errors, 3 = fatal errors.

See `docs/keil_skills.md` for full CLI reference and debug command reference.

## Debug / Serial

- Port: COM13, 921600 baud, 8N1
- Startup: MCU sends `"Baa~~"` on first USART1 transmit after HAL init
- USB CDC: connects as virtual COM, streams raw ADC/FFT data for `upper/realtime_fft.py`

## MAVLink Interface (USART2)

Receives from flight controller: BATTERY_STATUS, ALTITUDE, GPS_RAW_INT, GLOBAL_POSITION_INT  
Sends to flight controller: DISTANCE_SENSOR (min 50 cm, max 500 m, 30° FOV)

## CubeMX

Device config in `FMCW.ioc`. Re-generate with STM32CubeMX if peripheral clocks need changing. Generated files: `stm32h7xx_hal_msp.c`, `stm32h7xx_it.c`, `system_stm32h7xx.c`.

Do not manually edit CubeMX-generated sections (between `/* USER CODE BEGIN */` and `/* USER CODE END */` markers are safe).

## Serial Ports

| Port | Type | Baud | Purpose |
|------|------|------|---------|
| COM13 | ST-Link VCP (hardware UART) | 921600 | USART1 debug output — always available, unaffected by firmware download |
| COM32 | USB CDC virtual port | — | `upper/realtime_fft.py` data stream — interrupted by firmware download, needs time to rejoin after reset |

Startup message `"Baa~~"` appears on **COM13** immediately after MCU reset.

## Debugger

- Adapter: **ST-Link** (single connected unit)
- Driver: `STLink\ST-LINKIII-KEIL_SWO.dll`
- Debug init script: `MDK-ARM/debug_radar.ini` (sets breakpoint at `radar_laser_fusion`, watches `dist_filted` and `signal_quality`)
- Reset MCU from CLI: `STM32_Programmer_CLI.exe -c port=SWD -rst`

## Notes

- AT7456E OSD driver (`Drivers/others/AT7456E.c/h`) is permanently abandoned — leftover from a failed experiment, will not return.
- USART1 baud rate: 921600 (confirmed).
