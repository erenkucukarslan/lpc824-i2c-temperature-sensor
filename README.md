# LPC824 I2C Temperature Sensor Interface

This project implements I2C communication on the NXP LPC824 microcontroller 
to interface with a digital temperature sensor (e.g., LM75 or similar).

## Overview
- I2C peripheral initialization
- Temperature data acquisition from sensor
- Data processing and display (via UART or LED indication)

## Hardware
- NXP LPC824 (Alakart)
- I2C temperature sensor (e.g., LM75)
- Optional UART terminal for data output

## Project Structure
- `src/` : Source files (.c, .h)
- `docs/` : Experiment documentation
- `README.md` : Project description

## How to Build
1. Open MCUXpresso IDE.
2. Create or open an LPC824 project.
3. Replace the project's source files with the files under `src/`.
4. Build and flash to the board.

