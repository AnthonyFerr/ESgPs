# esGpS



Warning: Contents may be vibecoded! 



This repo is a staging ground where I mess around with my esp32's GPS module. 



Current src is a (POC)^2 (proof-of-concept x piece-of-crap) that locates the nearest McDonalds based on live GPS data. For \~$20 altogether, this is a pretty neat standalone device that's accurate to a couple of meters!



\-- Building the Project -- 

You'll need the PlatformIO VSC extension installed. Using PlatformIO, run:

1. Build
2. Upload
3. Upload Filesystem Images



\-- Hardware Specs --

GY-NEO6MV2 NEO-6M GPS

ELEGOO ESP32 2.8-Inch Touch Display, 240x320 ILI9341, USB-C WiFi



This board seems to have an overlapping circuit for the USB-C port and UART. Basically, the USB-C connection will take precedence over the UART connector for data transmission, even if you are only using the USB-C connection for raw power (no data transmission). There are two work arounds for fixing this: 

1. Slightly unseat the USB cable (end with data pins) from the power source, allowing the UART receive line to operate (refactoring code required).
2. Splice the TX wire from the GPS module to connect to IO35 on the board. Since the pins aren't standalone, you'll need to burn a set of 4-pin connectors. This is my current setup, works like a dream, and what the current code supports. 

Note: I cannot conceive of a situation where you'd need to use the RX pin on the GPS module, so for now you'll only need to splice the TX wire to receive transmission into the board. 

