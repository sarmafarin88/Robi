name: build-esp32

on:
  workflow_dispatch:

jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4

      - name: Install arduino-cli
        run: |
          curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh
          echo "$PWD/bin" >> $GITHUB_PATH

      - name: Install ESP32 core
        run: |
          arduino-cli core update-index
          arduino-cli core install esp32:esp32@3.3.5

      - name: Install libraries
        run: |
          arduino-cli lib install "ArduinoJson"
          arduino-cli lib install "U8g2"
          arduino-cli lib install "Adafruit NeoPixel"
          git clone https://github.com/schreibfaul1/ESP32-audioI2S.git /tmp/ESP32-audioI2S

      - name: Build
        run: |
          mkdir -p build
          arduino-cli compile \
            --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app \
            --libraries /tmp \
            --output-dir build \
            ./firmware

      - name: Upload firmware
        uses: actions/upload-artifact@v4
        with:
          name: robi-firmware
          path: build/*.bin
