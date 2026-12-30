# Honeywell Door Sensor Alert System with libtrlsdr and ntfy

# Overview
This project sends a ntfy notification when a door or window sensor is opened or closed.
It requires a sensor that uses the Honeywell door sensor protocol (typically 345 MHz).

The program responds to the following signals:

| Signal              | Sent when...                                                            |
|---------------------|-------------------------------------------------------------------------|
| Door open / closed  | A magnet leaves or enters the sensor's range                            |
| Tamper open / close | The button inside the sensor's case is released or pressed              |
| I'm alive           | A set interval passes; shows the sensor is still powered and functional |

In the future I plan to add transmission capabilities to this program to trigger keychain 
beepers to act as a door signal. However, I currently have no way to transmit the signal 
so that is for a later time. I also plan on adding an ability for the computer
to play the alert sound.

# Hardware Requirements
- RAM: About 9mb
- RTL-SDR dongle
- Dongle compatible antenna
- Sensor that complies with the Honeywell protocol

# Software Requirements 
See **Pre Build Setup** below for instructions for installing
- Windows (need different build instructions for Mac and linux, should work otherwise)
- Cmake 4.3 or later
- MSYS2
- [librtlsdr](https://gitea.osmocom.org/sdr/rtl-sdr) (GPL-2.0-or-later), installed separately.


# Pre Build Setup
I hope these instructions are idiot-proof but an idiot also wrote them so
if you need some help feel free to message me.

**Download or clone the project**

## MSYS2
1. Download and install [MSYS2](https://www.msys2.org/)
2. Open **MSYS2 CLANG64**. Use this terminal for all following commands.
3. Run 
```bash
pacman -Syu
```
4. If the window closes, open it again and run ```pacman -Syu``` again
5. Run 
```bash
pacman -S mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-rtl-sdr
```
to install cmake, librtlsdr, Ninja, and Clang

## RTL-SDR Dongle
1. Get an official RTL-SDR dongle and some compatible antenna
   1. You can find places to buy the dongle on their website [here](https://www.rtl-sdr.com/buy-rtl-sdr-dvb-t-dongles/)
   2. I bought [this](https://a.co/d/0hMhcgdR) bundle from Amazon that includes the dongle and an antenna
   3. I can not ensure that this project will work with an unofficial dongle.
2. Set up the antenna by following the instructions [here](https://www.rtl-sdr.com/using-our-new-dipole-antenna-kit/) and plug in the dongle
3. Follow the setup instructions on the rtl-sdr blog website [here](https://www.rtl-sdr.com/rtl-sdr-quick-start-guide/)
   1. Follow the steps in the setup guide for SDR# to ensure that your dongle is working
4. Close SDR# and any other program using the dongle

## ntfy
1. Choose a long random name. Topic names are public, do not choose a short or simple name.
2. Create a file named "config.txt" in the root dir of the project
3. Copy the text from config.example.txt to config.txt
4. Change the value of message_board in config.txt to your chosen name
5. Download [ntfy](https://ntfy.sh/) on the device(s) you want to receive notifications on
6. Subscribe to the message board with the name you chose
7. Note: You may need to disable battery optimization so ntfy can run in the background


# Build and Run Instructions
Build: 
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
Run: 
```bash
./build/Doors.exe
```
Press Ctrl + C or esc to stop 


# Post Build Setup

## Device Settings File and General Config File
See deviceConfig.example.txt for an example of a device settings file.
See config.example.txt for an example of a config file.

## Config format rules
1. Settings must follow this format: [setting_name] \[setting_value].
2. Any number of spaces can be present before, after, or between the name and value.
3. Each setting must be on its own line.
4. Both files must be in the root dir of the project (with CMakeLists.txt and README.md)

### These settings are available for the config file:
| Setting                   | Description                                                                                               |
|---------------------------|-----------------------------------------------------------------------------------------------------------|
| message_board             | The message board where ntfy notifications will be sent.                                                  |
| no_devices_connected_wait | The number of seconds that the program waits before rechecking for a connected dongle when none are found |

### These settings are available for the device settings file:
| Setting                       | Description                                                                                                                   |
|-------------------------------|-------------------------------------------------------------------------------------------------------------------------------|
| frequency                     | The frequency that the dongle is listening for                                                                                |
| samples_per_second            | The number of times that the device will record the current signal per second                                                 |
| buffer_size                   | The number of bytes in the buffer. Each I/Q sample uses 2 bytes. Must be a multiple of 512                                    |
| gain                          | Gain in 10ths of a dB. Ex: 22.9dB = 229. Only applies on gain_mode 1.                                                         |
| gain_mode                     | 0 for automatic gain, 1 for manual gain. Note: automatic will adjust as the program runs and may cause misreads of the signal |
| threshold                     | Values at or above this value are considered a high signal                                                                    |
| samples_per_signal            | The number of samples that are considered 1 signal                                                                            |
| signal_change_threshold       | How many concurrent signals must change for the signal to be considered changed                                               |
| message_gap                   | How many concurrent low or high signals signifies that we are not receiving a signal anymore                                  |
| close                         | The code the sensor sends when it closes                                                                                      |
| open                          | The code the sensor sends when it opens                                                                                       |
| tamper_open                   | The code the sensor sends when the tamper switch is released                                                                  |
| tamper_close                  | The code the sensor sends when the tamper switch is pressed                                                                   |
| alive                         | The code the sensor sends on a set interval to say "I'm still alive"                                                          |
| do_calibration                | 1 to enable calibration, 0 to disable                                                                                         |
| max_message_size              | The maximum length of a message in bits                                                                                       |
| min_message_symbols           | The minimum number of symbols (I/Q pairs) for a message to be considered valid                                                |
| background_noise_measure_time | How many seconds the program should record background noise before listening for signals in the calibration step              |

## Creating the File
1. Plug in the dongle
2. Run the program
3. You should see the console print the line "Device name: [device_name_here]"
4. Create a .txt file with that name.
5. Copy the text from deviceConfig.example.txt to your new file
6. Only use the device name listed as "Device name: [device_name_here]".
   DO NOT use the device name listed as "Found [different_device_name_here]".
   
## Initial Tuning
1. Make sure that your antenna and door sensor are set up in the place that
   you will have them permanently located.
2. Start the program
3. Follow the instructions that the program displays.
4. Change the values in your device settings file to the recommended threshold.
5. If you can not reach your device to trigger it before the background
   noise measuring period ends change background_noise_measure_time in the device settings
   file to an appropriate number of seconds to reach the sensor. Rebuild the project. 
Alternatively, employ the help of a second person or elaborate contraption. If you 
use an elaborate contraption to trigger the sensor please tell me I would love to hear about it.

## Finding Sensor Codes
1. Complete all other setup steps
2. Launch the program
3. Trigger the device 
   1. If you see this message: "Device 315b1 No Known Event (128)" 
   then change the value in your device settings file of the action you just
   performed to the new code the program gave you. In this case I would 
   change the value of close to 128 because I closed the device, and it displayed code 128.
   2. If you see this message "Device 315b1 Open" or similar then the code
   and action already match and no action is needed.
4. WARNING: Missing settings fall back to default values that may not match your setup.

# Troubleshooting

### "No connected devices found."
If you see this message then the program can not see the device.
If the device is not plugged in plug it in. There is no need to
restart the program because it will reattempt connection every 5 seconds.
If the device is plugged in, unplug it, then plug it back in. Then,
check device manager under "Universal Serial Bus Devices" for the dongle. 
It may be called Bulk-In rather than RTL-SDR.

### I trigger the sensor but do not see a signal.
1. Are you on the correct frequency for your device?
2. Lower your threshold value in your device settings file and restart the project.
3. Check the batteries in the device.
4. Open SDR# and check for a signal there. 
5. Remove any large metal objects in between the sensor and antenna.

### I am receiving the signal but the program is not interpreting it correctly.
1. Restart the program and follow the instructions for the threshold tuning.
2. Change the threshold in your device settings file to the given value.
3. Adjust gain and threshold values until you get a clear signal. 
   You may need to decrease the threshold more if the device is a significant
   distance from the receiver or if there are obstacles in the way.
4. Remove any large metal objects in between the sensor and antenna.

### My program correctly interprets the message, but I don't receive a notification from ntfy.
1. Compare the name of the message board on ntfy and the name in config.txt. They must match exactly.
2. Open your device's settings for ntfy and allow it to run in the background/disable battery optimization.
3. Ensure both devices are connected to the internet. 
4. Refer to ntfy's help section for further assistance.

### I do not know what frequency my device transmits at.
1. Find the FCC ID of your device. It is typically printed on the label. Then visit the [FCCID](https://www.fcc.gov/oet/ea/fccid) and search that ID to find the frequency.
2. Use a frequency scanning plugin on SDR# to scan for the device's signal.
3. Use trial and error with common frequencies. (315, 345, 433.92, 868, 915)


# Project Inspiration and Process

#### The beginning
I started this project because I found a sensor that someone else left behind and I wanted to use it.
My first thought was to get a preexisting base station from the company that made the sensor to handle
the interactions. However, after checking the company's website I realized that it would cost about $140
for the setup and required a $30/month subscription. College student me does not have the money for that.
At the time I did not know that the sensor used the [Honeywell protocol](https://triq.org/rtl_433-testing/protocols/honeywell/)
and assumed that the company would use their own proprietary protocol. So I went ahead and bought the rtl-sdr
dongle with absolutely no knowledge about radios and some false confidence from a networks class I had
just finished. 

#### Getting started
Once the dongle arrived I used [SDR#](https://airspy.com/download/) and [URH](https://github.com/jopohl/urh)
to attempt to decode the protocol manually. I initially disregarded the Honeywell protocol because I interpreted
the message with NRZ encoding rather than Manchester. After significant struggle decoding the protocol I 
downloaded the [rtl_433](https://github.com/merbanan/rtl_433) plugin for SDR#. To my amazement it realized
that the sensor was using the Honeywell protocol and decoded it for me. Now I know that I can write a
program for this because I know the protocol. 

#### Programming
I wrote the program in C because I wanted more practice in the language. 
This program is far from perfect, but it works for my needs and that's what matters.
I learned a lot about software defined radios and parsing settings from a file.

## Legal

### License

This project is licensed under the MIT License. See the `LICENSE` file.

Copyright © 2026 Kyle Dickson

### Third-party software

| Component | License          |
|-----------|------------------|
| librtlsdr | GPL-2.0-or-later |

librtlsdr is installed separately. 
The MIT License covers only this project's own code. 

### Disclaimer

This software is provided "as is", without warranty of any kind. 
It is not a certified security, fire, or life-safety system. 
Alerts can be delayed or missed. 
Do not rely on it to protect people or property.

### Radio and privacy

Use this software only with sensors you own or have permission to monitor. 
Laws on receiving radio signals vary by location.

### Trademarks

This project is not affiliated with or endorsed by Honeywell, RTL-SDR Blog, or ntfy. 
Product names belong to their owners.

# Contact Info
GitHub @KyleDicksonx
Email KyleO.Dickson@gmail.com