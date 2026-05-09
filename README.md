##DIY Bluetooth (BTHome) battery-powered CO2 Meter for Home Assistant

This is my attempt to build an affordable CO2 sensor for Home Assistant, which is not tied to wall power outlet. It uses a very cheap NRF52840 SuperMini board form AliExpress, which has a very low power consumption, allowing a single 18560 cell to last for 2,5 months. 

<img src="https://github.com/oxyphil-x/CO2-BTHome-sensor/blob/main/gallery/IMG_20251206_211243.jpg" width="500" />

For CO2 measurement an SCD40/41 sensor is being used. The sensor current draw is pretty significant (peak at 50 mA), so the measurement is carried out every 1 minute. This allows a single 18650 2500 mAh cell to last for 2,5 months.

For data display I use an E-Ink module from Aliexpress. It has near zero power consumption and fits perfectly. 

Data is sent over Bluetooth unidirectionally. Only small advertising packets are being sent each minute, the rest of the time the device is sleeping. BTHome protocol is used for this.
The project uses Arduino and PlatformIO. NRF52840 is supported by Arduino, but the NRF52840 SuperMini board neds to be added separately to PlatformIO using [this](https://github.com/ICantMakeThings/Nicenano-NRF52-Supermini-PlatformIO-Support) instruction.

This is my first published project ever. I'm working on more detailed instructions, but lack free time, sorry. 

Thanks:
- [BTHOME](https://bthome.io/) simple Bluetooth sensor protocol with Home Assistant support
- [BTHOME client example](https://github.com/Chreece/BTHomeV2-ESP32-example) by Chreece
- [NRF52840 board definition for PlatformiIO](https://github.com/ICantMakeThings/Nicenano-NRF52-Supermini-PlatformIO-Support) by ICantMakeThings
- [GxEPD2](https://github.com/ZinggJM/GxEPD2) excellent Arduino library for E-Ink displays