---
title: "What you take on with your own board"
description: "What you take on yourself when you run the Apollo Automation Pulse firmware on your own board, and where to get help."
sidebar:
  order: 6
---

The firmware is the same, with every league and setting. The prebuilt firmware for the MoonHub75 pinout gets every release. The differences are in the hardware, the install and the support.

## You supply the hardware

You supply the board, the panels, the case, the stand and the power supply. Size the supply for your panels (see [Panels and power](/diy/panels/#power)).

## Your own installer

A board you built on the MoonHub75 pinout installs from the [installer for boards on the MoonHub75 pinout](https://apolloautomation.github.io/gameday-scoreboard-main/install/diy/), which asks for your layout before you install. An Apollo M-1 installs from the [Apollo installer](https://install.apolloautomation.com/#/m-1) instead. The scoreboard75 controller board has its own pins and its own choice under [Other boards you built](https://apolloautomation.github.io/gameday-scoreboard-main/#other-boards) on the home page, so never pick it for a board on the MoonHub75 pinout. See [Install the firmware](/diy/install/).

## Layout default

The scoreboard75 build starts two panels wide. The one-panel build, which the Apollo M-1 also runs, starts as one 64x64 panel, and that's also where a factory reset returns it. A board installed with the 128x64 choice switches to the one-panel build at its first update. A factory reset after that returns it to 64x64 too, so pick the 128x64 layout again on the device page.

## The boot button

On the Apollo M-1 the button is on the controller. On your board it's whatever you wired to GPIO0, usually the BOOT button. It does the same things: a click turns the panel on or off, a hold of about 2 seconds shows the panel's IP address and a QR code that opens it, and longer holds reset Wi-Fi or erase everything.

<figure class="panel-shot" data-panel="128x64">

![The address shown while the button is pressed](../../../assets/panel/button-address-128x64.png)

<figcaption>The address after a hold of about 2 seconds, 128x64. Drawn by the panel's software.</figcaption>
</figure>

Nothing resets until you let go of the button. Hold it and the screen counts down from 5 seconds. Let go between 10 and 20 seconds to reset Wi-Fi, or between 20 and 30 seconds for a factory reset. At 30 seconds it says **Release to / cancel**, and letting go then resets nothing. See [Buttons and resets](/using/buttons-and-resets/).

## Check every pixel

Before you rely on a board you built, check it yourself. Once your panel is on Wi-Fi, start the same test screen from a computer on your network:

```sh
curl -X POST "http://gameday-xxxxxx.local/gameday/action?do=qc"
```

Put your panel's name in place of `gameday-xxxxxx`. The panel lights red, green, blue and white for 2 seconds each, walks a white line down all 64 rows, then shows the firmware version, the PSRAM size, the Wi-Fi signal and the panel size. It runs round and round. Press the button once to pass the button test and finish, or it stops by itself after 2 minutes.

## Support is on GitHub

For a panel you built, [open an issue on GitHub](https://github.com/ApolloAutomation/gameday-scoreboard-main/issues). Bug reports from DIY builds are welcome. The firmware version (the Firmware row on the device page), your board and your panel layout save a round of questions, and a photo of the panel helps more than anything. Issues are public, so leave out Wi-Fi passwords.

## Rather not build one?

The [Apollo Automation M-1 LED Matrix](https://apolloautomation.com/products/m-1-led-matrix) needs no wiring: if the controller came separately, press it onto the back of the panel. Install this firmware on it once from your browser. See [Install Apollo Pulse on your M-1](/get-started/install-firmware/).
