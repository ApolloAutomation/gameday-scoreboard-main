---
title: "DIY: run it on your own board"
description: "Run the open-source Apollo Automation Pulse firmware on an ESP32-S3 HUB75 board and panel you put together yourself."
sidebar:
  order: 1
---

Apollo Automation Pulse is made for the [Apollo M-1 LED Matrix](https://apolloautomation.com/products/m-1-led-matrix). The firmware is also open source under the MIT license, so if you build your own ESP32-S3 HUB75 controller and panel, you can run it for free, with every league, display and setting. A panel running it answers at `gameday-xxxxxx.local`, with its own six characters.

These pages are for people who build their own. Have an Apollo M-1? Start at [Install Apollo Pulse on your M-1](/get-started/install-firmware/) instead.

## What you need

- An ESP32-S3 board with 16 MB of flash and 8 MB of octal PSRAM, like a dev board with an N16R8 module, on the MoonHub75 pinout. The [Apollo M-1 LED Matrix](https://apolloautomation.com/products/m-1-led-matrix) (Rev6) and a MoonHub75 board are already wired that way.
- A button from GPIO0 to ground. The BOOT button on most dev boards is already wired that way.
- One 64x64 HUB75 panel, two to four 64x64 panels side by side, four in two rows of two, or one 128x64 panel.
- A 5 V power supply rated for all the panels.
- A 2.4 GHz Wi-Fi network. The panel doesn't join 5 GHz networks.
- A USB cable and a computer with Chrome or Edge for the first install.

## The path

1. Choose a board. [Boards](/diy/boards/) covers the Apollo M-1 and the MoonHub75, a bare ESP32-S3 wired to the same pins, and other boards.
2. Wire the panel and power it. [Panels and power](/diy/panels/) covers sizes, chaining panels and the supply.
3. Install from the installer for boards on the MoonHub75 pinout. [Install the firmware](/diy/install/) walks through it and explains how updates reach your board.
4. Set it up like any owner. Joining Wi-Fi and picking a team work the same as on an Apollo M-1. Follow [Connect your panel to Wi-Fi](/get-started/setup/).

## More for builders

- [Build it yourself](/diy/build-from-source/) compiles the firmware from the YAML with ESPHome, for a board with its own pins or a change of your own.
- [What you take on with your own board](/diy/whats-different/) lists the hardware, install and support differences, and where to get help.
