# WOOHP Compact

ESP32-S3 firmware using PlatformIO, Arduino and TFT_eSPI.

## Setup

Open this directory in VS Code with the PlatformIO extension. Build with `pio run`.

For Wi-Fi, copy `include/secrets.example.h` to `include/secrets.h` and replace the placeholders locally. The private file is ignored by Git. Without it, the firmware uses the placeholder configuration and Wi-Fi remains unconfigured.

Upload with `pio run -t upload` and monitor with `pio device monitor` (115200 baud).

Never commit actual Wi-Fi credentials or generated firmware binaries.
